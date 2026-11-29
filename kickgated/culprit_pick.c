/*
 * The culprit decision (see culprit_pick.h). No OS calls.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "culprit_pick.h"

#include <string.h>

int kg_name_matches(const char *pattern, const char *name)
{
    size_t pl = strlen(pattern);
    if (pl > 0 && pattern[pl - 1] == '*') return strncmp(pattern, name, pl - 1) == 0;
    return strcmp(pattern, name) == 0;
}

static int is_protected(int pid, const char *const *protect, int n, kg_name_fn name_of, void *ctx)
{
    const char *name = name_of != NULL ? name_of(pid, ctx) : NULL;
    if (name == NULL) return 0;
    for (int i = 0; i < n; i++) if (protect[i] != NULL && kg_name_matches(protect[i], name)) return 1;
    return 0;
}

int kg_pick_culprit(const kg_thread_t *t, int n, int min_priority, uint64_t window_ns,
                    const char *const *protect, int nprotect, kg_name_fn name_of, void *ctx, kg_pick_t *out)
{
    int tried[8], ntried = 0;
    for (int round = 0; round < 8; round++) {
        /* the process with the most running time above the services, not yet tried */
        int best = 0;
        uint64_t best_total = 0;
        for (int j = 0; j < n; j++) {
            if (t[j].ran_ns == 0 || t[j].prio < min_priority) continue;
            int skip = 0;
            for (int k = 0; k < ntried; k++) if (tried[k] == t[j].pid) skip = 1;
            if (skip) continue;
            uint64_t total = 0;
            for (int k = 0; k < n; k++) if (t[k].pid == t[j].pid && t[k].prio >= min_priority) total += t[k].ran_ns;
            if (total > best_total) { best_total = total; best = t[j].pid; }
        }
        if (best == 0 || best_total * 2u < window_ns) return 0;
        tried[ntried++] = best;

        int top = -1;
        for (int j = 0; j < n; j++)
            if (t[j].pid == best && t[j].prio >= min_priority && (top < 0 || t[j].ran_ns > t[top].ran_ns)) top = j;

        memset(out, 0, sizeof *out);
        out->ran_ns = best_total;
        int who = best, who_tid = t[top].tid;
        /* A server thread runs each request at its client's priority. If a client is
         * REPLY-blocked on the hot process at that priority, the culprit is the client. */
        int client = -1;
        for (int j = 0; j < n; j++)
            if (t[j].reply_blocked && t[j].blocked_pid == best && t[j].pid != best && t[j].prio == t[top].prio && client < 0)
                client = j;
        if (client >= 0) { out->via_pid = best; who = t[client].pid; who_tid = t[client].tid; }
        if (is_protected(who, protect, nprotect, name_of, ctx)) continue;

        out->pid = who;
        out->tid = who_tid;
        for (int j = 0; j < n; j++) {
            if (t[j].pid != who) continue;
            if (t[j].tid == who_tid) { out->prio = t[j].prio; out->policy = t[j].policy; }
            /* every thread at or above the services' priority, whether or not it ran: with
             * SCHED_FIFO on one CPU, equal-priority threads take turns */
            if ((t[j].tid == who_tid || t[j].prio >= min_priority) && out->ntids < KG_PICK_MAX_TIDS) {
                out->tids[out->ntids] = t[j].tid;
                out->policies[out->ntids] = t[j].policy;
                out->ntids++;
            }
        }
        return 1;
    }
    return 0;
}
