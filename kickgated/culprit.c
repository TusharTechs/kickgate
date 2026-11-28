/*
 * Culprit scan (see culprit.h). QNX /proc interface: DCMD_PROC_TIDSTATUS,
 * DCMD_PROC_MAPDEBUG_BASE; SchedSet to lower a thread of another process.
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

int kg_name_matches(const char *pattern, const char *name)
{
    size_t pl = strlen(pattern);
    if (pl > 0 && pattern[pl - 1] == '*') return strncmp(pattern, name, pl - 1) == 0;
    return strcmp(pattern, name) == 0;
}

static int is_protected(const char *name, const char *const *protect, int n)
{
    for (int i = 0; i < n; i++) if (protect[i] != NULL && kg_name_matches(protect[i], name)) return 1;
    return 0;
}

int kg_find_culprit(int min_priority, const char *const *protect, int nprotect, uint32_t sample_ms, kg_culprit_t *out)
{
    static sample_t a[MAX_THREADS], b[MAX_THREADS];
    static uint64_t ran[MAX_THREADS];
    uint64_t t0 = mono_ns();
    int na = snapshot(a);
    if (na < 0) return -1;
    struct timespec ts = { (time_t)(sample_ms / 1000u), (long)(sample_ms % 1000u) * 1000000L };
    nanosleep(&ts, NULL);
    int nb = snapshot(b);
    uint64_t window = mono_ns() - t0;
    if (nb < 0) return -1;

    /* running time of each thread that is at or above the services' priority */
    for (int j = 0; j < nb; j++) {
        ran[j] = 0;
        if (b[j].prio < min_priority) continue;
        for (int i = 0; i < na; i++) {
            if (a[i].pid != b[j].pid || a[i].tid != b[j].tid) continue;
            ran[j] = b[j].sutime > a[i].sutime ? b[j].sutime - a[i].sutime : 0;
            break;
        }
    }
    /* candidate processes by total running time, most first; skip protected ones */
    pid_t tried[8];
    int ntried = 0;
    for (int round = 0; round < 8; round++) {
        pid_t best = 0;
        uint64_t best_total = 0;
        for (int j = 0; j < nb; j++) {
            if (ran[j] == 0) continue;
            int skip = 0;
            for (int k = 0; k < ntried; k++) if (tried[k] == b[j].pid) skip = 1;
            if (skip) continue;
            uint64_t total = 0;
            for (int k = 0; k < nb; k++) if (b[k].pid == b[j].pid) total += ran[k];
            if (total > best_total) { best_total = total; best = b[j].pid; }
        }
        if (best == 0 || best_total * 2u < window) return 0;
        tried[ntried++] = best;

        /* the thread of that process that ran most */
        int top = -1;
        for (int j = 0; j < nb; j++) if (b[j].pid == best && (top < 0 || ran[j] > ran[top])) top = j;

        memset(out, 0, sizeof *out);
        out->ran_ns = best_total;
        out->window_ns = window;
        pid_t who = best;
        int who_tid = b[top].tid;
        /* A server thread runs each request at its client's priority (QNX priority
         * inheritance on MsgReceive). If a client is REPLY-blocked on this process at the
         * priority the hot thread runs at, the server is working for that client. */
        {
            int client = -1;
            for (int j = 0; j < nb; j++)
                if (b[j].state == STATE_REPLY && b[j].blocked_pid == best && b[j].pid != best && b[j].prio == b[top].prio &&
                    (client < 0 || b[j].prio > b[client].prio)) client = j;
            if (client >= 0) {
                out->via_pid = best;
                exe_name(best, out->via_name, sizeof out->via_name);
                who = b[client].pid;
                who_tid = b[client].tid;
            }
        }
        exe_name(who, out->name, sizeof out->name);
        if (is_protected(out->name, protect, nprotect)) continue;   /* e.g. a system server */

        out->pid = who;
        out->tid = who_tid;
        for (int j = 0; j < nb; j++) {
            if (b[j].pid != who) continue;
            if (b[j].tid == who_tid) { out->priority = b[j].prio; out->policy = b[j].policy; }
            /* every thread of the culprit at or above the services' priority, whether or
             * not it ran in the window: with SCHED_FIFO on one CPU, threads of equal
             * priority take turns, and lowering only the one seen running hands the CPU
             * to the next */
            int take = b[j].tid == who_tid || b[j].prio >= min_priority;
            if (take && out->ntids < KG_CULPRIT_MAX_TIDS) {
                out->tids[out->ntids] = b[j].tid;
                out->policies[out->ntids] = b[j].policy;
                out->ntids++;
            }
        }
        if (out->ntids == 0) { out->tids[0] = who_tid; out->policies[0] = out->policy; out->ntids = 1; }
        return 1;
    }
    return 0;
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
