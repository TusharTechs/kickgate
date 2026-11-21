/*
 * Culprit scan (see culprit.h). QNX /proc interface: DCMD_PROC_INFO, DCMD_PROC_TIDSTATUS.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "culprit.h"

#include <dirent.h>
#include <devctl.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/neutrino.h>
#include <sys/procfs.h>
#include <time.h>
#include <unistd.h>

#define MAX_THREADS 1024

typedef struct { pid_t pid; int tid; int prio; int policy; uint64_t sutime; } sample_t;

static int open_proc(pid_t pid)
{
    char path[64];
    snprintf(path, sizeof path, "/proc/%d/ctl", (int)pid);
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        snprintf(path, sizeof path, "/proc/%d/as", (int)pid);
        fd = open(path, O_RDONLY);
    }
    return fd;
}

/* calls fn for every thread of pid; returns threads visited or -1 */
static int each_thread(pid_t pid, void (*fn)(const procfs_status *, void *), void *arg)
{
    int fd = open_proc(pid);
    if (fd < 0) return -1;
    int n = 0;
    for (int tid = 1; n < MAX_THREADS; n++) {
        procfs_status ts;
        memset(&ts, 0, sizeof ts);
        ts.tid = (pthread_t)tid;
        if (devctl(fd, DCMD_PROC_TIDSTATUS, &ts, sizeof ts, NULL) != EOK) break;
        if ((int)ts.tid < tid) break;
        fn(&ts, arg);
        tid = (int)ts.tid + 1;
    }
    close(fd);
    return n;
}

struct minp { int min; };
static void min_cb(const procfs_status *ts, void *arg)
{
    struct minp *m = arg;
    if (m->min == 0 || ts->priority < m->min) m->min = ts->priority;
}

int kg_min_priority(const pid_t *pids, int n)
{
    struct minp m = { 0 };
    for (int i = 0; i < n; i++) if (pids[i] > 0) each_thread(pids[i], min_cb, &m);
    return m.min;
}

struct snap { sample_t *s; int n; };
static void snap_cb(const procfs_status *ts, void *arg)
{
    struct snap *sp = arg;
    if (sp->n >= MAX_THREADS) return;
    sample_t *x = &sp->s[sp->n++];
    x->pid = ts->pid; x->tid = (int)ts->tid; x->prio = ts->priority; x->policy = ts->policy; x->sutime = ts->sutime;
}

static int excluded(pid_t pid, const pid_t *ex, int nex)
{
    if (pid <= 1 || pid == getpid()) return 1;      /* kernel/idle threads, ourselves */
    for (int i = 0; i < nex; i++) if (ex[i] == pid) return 1;
    return 0;
}

static int snapshot(sample_t *s, const pid_t *ex, int nex)
{
    DIR *d = opendir("/proc");
    if (d == NULL) return -1;
    struct snap sp = { s, 0 };
    for (struct dirent *e; (e = readdir(d)) != NULL;) {
        char *end;
        long pid = strtol(e->d_name, &end, 10);
        if (*end != '\0' || pid <= 0 || excluded((pid_t)pid, ex, nex)) continue;
        each_thread((pid_t)pid, snap_cb, &sp);
    }
    closedir(d);
    return sp.n;
}

static uint64_t mono_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

static void exe_name(pid_t pid, char *out, size_t cap)
{
    snprintf(out, cap, "pid-%d", (int)pid);
    int fd = open_proc(pid);
    if (fd < 0) return;
    struct { procfs_debuginfo info; char buf[PATH_MAX]; } m;
    memset(&m, 0, sizeof m);
    if (devctl(fd, DCMD_PROC_MAPDEBUG_BASE, &m, sizeof m, NULL) == EOK && m.info.path[0] != '\0') {
        const char *b = strrchr(m.info.path, '/');
        snprintf(out, cap, "%s", b != NULL ? b + 1 : m.info.path);
    }
    close(fd);
}

int kg_find_culprit(int min_priority, const pid_t *exclude, int nexclude, uint32_t sample_ms, kg_culprit_t *out)
{
    static sample_t a[MAX_THREADS], b[MAX_THREADS];
    uint64_t t0 = mono_ns();
    int na = snapshot(a, exclude, nexclude);
    if (na < 0) return -1;
    struct timespec ts = { (time_t)(sample_ms / 1000u), (long)(sample_ms % 1000u) * 1000000L };
    nanosleep(&ts, NULL);
    int nb = snapshot(b, exclude, nexclude);
    uint64_t window = mono_ns() - t0;
    if (nb < 0) return -1;

    int best = -1;
    uint64_t best_ran = 0;
    for (int j = 0; j < nb; j++) {
        if (b[j].prio < min_priority) continue;
        for (int i = 0; i < na; i++) {
            if (a[i].pid != b[j].pid || a[i].tid != b[j].tid) continue;
            uint64_t ran = b[j].sutime > a[i].sutime ? b[j].sutime - a[i].sutime : 0;
            if (ran > best_ran) { best_ran = ran; best = j; }
            break;
        }
    }
    if (best < 0 || best_ran * 2u < window) return 0;
    memset(out, 0, sizeof *out);
    out->pid = b[best].pid;
    out->tid = b[best].tid;
    out->priority = b[best].prio;
    out->policy = b[best].policy;
    out->ran_ns = best_ran;
    out->window_ns = window;
    exe_name(out->pid, out->name, sizeof out->name);
    return 1;
}

int kg_demote(kg_culprit_t *c, int priority)
{
    struct sched_param sp;
    memset(&sp, 0, sizeof sp);
    sp.sched_priority = priority;
    if (SchedSet(c->pid, c->tid, c->policy, &sp) == -1) return -1;
    c->demoted_to = priority;
    return 0;
}
