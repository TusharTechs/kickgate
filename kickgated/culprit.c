/*
 * Culprit scan (see culprit.h). QNX /proc interface: DCMD_PROC_TIDSTATUS,
 * DCMD_PROC_MAPDEBUG_BASE; SchedSet to lower a thread of another process.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "culprit.h"
#include "culprit_pick.h"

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
#include <sys/states.h>
#include <time.h>
#include <unistd.h>

#define MAX_THREADS 1024

typedef struct {
    pid_t pid; int tid; int prio; int real_prio; int policy; int state; pid_t blocked_pid; uint64_t sutime;
} sample_t;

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
    x->pid = ts->pid; x->tid = (int)ts->tid; x->prio = ts->priority; x->real_prio = ts->real_priority;
    x->policy = ts->policy; x->state = ts->state; x->sutime = ts->sutime;
    x->blocked_pid = ts->state == STATE_REPLY ? ts->blocked.connect.pid : 0;
}

static int snapshot(sample_t *s)
{
    DIR *d = opendir("/proc");
    if (d == NULL) return -1;
    struct snap sp = { s, 0 };
    for (struct dirent *e; (e = readdir(d)) != NULL;) {
        char *end;
        long pid = strtol(e->d_name, &end, 10);
        if (*end != '\0' || pid <= 1 || pid == getpid()) continue;   /* kernel/idle, ourselves */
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

struct names { int pid[64]; char name[64][64]; int n; };

static const char *name_of(int pid, void *ctx)
{
    struct names *nm = ctx;
    for (int i = 0; i < nm->n; i++) if (nm->pid[i] == pid) return nm->name[i];
    if (nm->n >= 64) return NULL;
    nm->pid[nm->n] = pid;
    exe_name((pid_t)pid, nm->name[nm->n], sizeof nm->name[0]);
    return nm->name[nm->n++];
}

int kg_find_culprit(int min_priority, const char *const *protect, int nprotect, uint32_t sample_ms, kg_culprit_t *out)
{
    static sample_t a[MAX_THREADS], b[MAX_THREADS];
    static kg_thread_t t[MAX_THREADS];
    uint64_t t0 = mono_ns();
    int na = snapshot(a);
    if (na < 0) return -1;
    struct timespec ts = { (time_t)(sample_ms / 1000u), (long)(sample_ms % 1000u) * 1000000L };
    nanosleep(&ts, NULL);
    int nb = snapshot(b);
    uint64_t window = mono_ns() - t0;
    if (nb < 0) return -1;

    for (int j = 0; j < nb; j++) {
        t[j] = (kg_thread_t){ .pid = b[j].pid, .tid = b[j].tid, .prio = b[j].prio, .policy = b[j].policy,
                              .reply_blocked = b[j].state == STATE_REPLY, .blocked_pid = b[j].blocked_pid };
        for (int i = 0; i < na; i++) {
            if (a[i].pid != b[j].pid || a[i].tid != b[j].tid) continue;
            t[j].ran_ns = b[j].sutime > a[i].sutime ? b[j].sutime - a[i].sutime : 0;
            break;
        }
    }
    static struct names nm;
    nm.n = 0;
    kg_pick_t p;
    if (!kg_pick_culprit(t, nb, min_priority, window, protect, nprotect, name_of, &nm, &p)) return 0;

    memset(out, 0, sizeof *out);
    out->pid = p.pid;
    out->tid = p.tid;
    out->priority = p.prio;
    out->policy = p.policy;
    out->ran_ns = p.ran_ns;
    out->window_ns = window;
    out->ntids = p.ntids;
    for (int i = 0; i < p.ntids && i < KG_CULPRIT_MAX_TIDS; i++) { out->tids[i] = p.tids[i]; out->policies[i] = p.policies[i]; }
    snprintf(out->name, sizeof out->name, "%s", name_of(p.pid, &nm) ? name_of(p.pid, &nm) : "?");
    if (p.via_pid) {
        out->via_pid = p.via_pid;
        snprintf(out->via_name, sizeof out->via_name, "%s", name_of(p.via_pid, &nm) ? name_of(p.via_pid, &nm) : "?");
    }
    return 1;
}

int kg_demote(kg_culprit_t *c, int priority)
{
    int lowered = 0;
    for (int i = 0; i < c->ntids; i++) {
        struct sched_param sp;
        memset(&sp, 0, sizeof sp);
        sp.sched_priority = priority;
        if (SchedSet(c->pid, c->tids[i], c->policies[i], &sp) != -1) lowered++;
    }
    if (lowered == 0) return -1;
    c->demoted_to = priority;
    return 0;
}
