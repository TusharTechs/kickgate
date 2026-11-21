/*
 * Culprit scan: which thread is taking the CPU from the supervised services.
 *
 * Two samples of every thread's accumulated running time, taken sample_ms apart,
 * through the /proc interface. The culprit is the thread that ran most in between,
 * at or above the given priority, if it ran for at least half the interval.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef KICKGATE_CULPRIT_H
#define KICKGATE_CULPRIT_H

#include <stdint.h>
#include <sys/types.h>

typedef struct {
    pid_t    pid;
    int      tid;
    int      priority;         /* at the second sample */
    int      policy;
    char     name[64];         /* executable base name */
    uint64_t ran_ns;           /* running time between the samples */
    uint64_t window_ns;        /* time between the samples */
    int      demoted_to;       /* 0 if not demoted */
} kg_culprit_t;

/* lowest current priority among the threads of these processes (0 if none readable) */
int kg_min_priority(const pid_t *pids, int n);

/* 1 culprit found, 0 none, -1 /proc unusable. Threads of pids in exclude[] are ignored. */
int kg_find_culprit(int min_priority, const pid_t *exclude, int nexclude, uint32_t sample_ms, kg_culprit_t *out);

/* lower the culprit thread to the given priority, keeping its policy; 0 on success */
int kg_demote(kg_culprit_t *c, int priority);

#endif
