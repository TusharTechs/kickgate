/*
 * Culprit scan: which process is taking the CPU from the supervised services.
 *
 * Two samples of every thread's accumulated running time, sample_ms apart, through the
 * /proc interface. Threads at or above the services' priority are summed per process;
 * the process that ran most is the culprit if it ran for at least half the interval and
 * its executable is not on the protected list (system servers, the supervisor itself).
 *
 * A server thread runs each request at its client's priority (QNX priority inheritance
 * on MsgReceive). If a client is REPLY-blocked on the hot process at the priority the
 * hot thread runs at, the server is working for that client: lowering the server would
 * be undone at its next MsgReceive, so the culprit is that client.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef KICKGATE_CULPRIT_H
#define KICKGATE_CULPRIT_H

#include <stdint.h>
#include <sys/types.h>

#define KG_CULPRIT_MAX_TIDS 16

typedef struct {
    pid_t    pid;
    int      tid;                         /* the thread that ran most */
    int      priority;                    /* its priority at the second sample */
    int      policy;
    char     name[64];                    /* executable base name */
    uint64_t ran_ns;                      /* running time of the whole process between samples */
    uint64_t window_ns;                   /* time between the samples */
    int      ntids;                       /* threads to lower: every thread of the process */
    int      tids[KG_CULPRIT_MAX_TIDS];   /* at or above the services' priority */
    int      policies[KG_CULPRIT_MAX_TIDS];
    pid_t    via_pid;                     /* the server that was running on its behalf (0: none) */
    char     via_name[64];
    int      demoted_to;                  /* 0 if not demoted */
    int      stopped;                     /* paused with SIGSTOP (repeat offender) */
} kg_culprit_t;

/* lowest current priority among the threads of these processes (0 if none readable) */
int kg_min_priority(const pid_t *pids, int n);

/* 1 culprit found, 0 none, -1 /proc unusable. protect[] holds executable base names
 * that are never chosen ("name" or a prefix ending in '*'). */
int kg_find_culprit(int min_priority, const char *const *protect, int nprotect, uint32_t sample_ms, kg_culprit_t *out);

/* lower every listed thread of the culprit to the given priority, keeping its policy;
 * 0 if at least one thread was lowered */
int kg_demote(kg_culprit_t *c, int priority);

/* "name" or "prefix*" match against an executable base name */
int kg_name_matches(const char *pattern, const char *name);

#endif
