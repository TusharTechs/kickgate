/*
 * The culprit decision, without OS calls (unit-tested on the host): given each thread's
 * priority, state and running time over the sampling window, choose the process that is
 * taking the CPU from the services, and the threads to lower.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef KICKGATE_CULPRIT_PICK_H
#define KICKGATE_CULPRIT_PICK_H

#include <stdint.h>

#define KG_PICK_MAX_TIDS 16

typedef struct {
    int      pid, tid;
    int      prio;            /* current priority at the second sample */
    int      policy;
    int      reply_blocked;   /* the thread is REPLY-blocked on a server ... */
    int      blocked_pid;     /* ... in this process */
    uint64_t ran_ns;          /* running time between the samples (0 if unknown) */
} kg_thread_t;

typedef struct {
    int      pid, tid;        /* the culprit process and its thread that ran most */
    int      prio, policy;
    uint64_t ran_ns;          /* the hot process's running time in the window */
    int      via_pid;         /* the server that ran on the culprit's behalf (0: none) */
    int      ntids;
    int      tids[KG_PICK_MAX_TIDS];
    int      policies[KG_PICK_MAX_TIDS];
} kg_pick_t;

/* name_of(pid, ctx): the executable base name of pid, for the protected-name check */
typedef const char *(*kg_name_fn)(int pid, void *ctx);

/* 1 culprit chosen, 0 none. Threads below min_priority are ignored; a process must
 * have run for at least half the window; protected names ("name" or "prefix*") are
 * never chosen. */
int kg_pick_culprit(const kg_thread_t *t, int n, int min_priority, uint64_t window_ns,
                    const char *const *protect, int nprotect, kg_name_fn name_of, void *ctx, kg_pick_t *out);

int kg_name_matches(const char *pattern, const char *name);

#endif
