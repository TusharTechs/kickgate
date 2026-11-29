/* Fuzz target for the culprit decision (kickgated/culprit_pick.c). The input is a list of
 * thread samples; after every decision its properties are checked, a violation aborts:
 *   a chosen process has a thread at or above the floor, or is a client REPLY-blocked on a
 *   process that does; it is never a protected name; it ran (directly or through its
 *   server) at least half the window; every thread to lower belongs to it. */
#include "culprit_pick.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(c) do { if (!(c)) { fprintf(stderr, "culprit property violated: %s (line %d)\n", #c, __LINE__); abort(); } } while (0)

static const char *name_of(int pid, void *ctx) { (void)ctx; return pid % 7 == 0 ? "io-sock" : "job"; }
static const char *const PROTECT[] = { "io-sock" };

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    kg_thread_t t[64];
    int nt = 0;
    if (n < 2) return 0;
    int floor = d[0] % 40;
    uint64_t window = 100000u + (uint64_t)d[1] * 1000u;
    for (size_t i = 2; i + 5 < n && nt < 64; i += 6) {
        t[nt].pid = 1 + d[i] % 12;
        t[nt].tid = 1 + d[i + 1] % 4;
        t[nt].prio = d[i + 2] % 64;
        t[nt].policy = 1;
        t[nt].reply_blocked = d[i + 3] & 1;
        t[nt].blocked_pid = 1 + (d[i + 3] >> 1) % 12;
        t[nt].ran_ns = (uint64_t)d[i + 4] * 1000u + (uint64_t)d[i + 5] * 100u;
        nt++;
    }
    kg_pick_t p;
    if (!kg_pick_culprit(t, nt, floor, window, PROTECT, 1, name_of, NULL, &p)) return 0;
    REQUIRE(p.pid != 0 && p.ntids >= 1 && p.ntids <= KG_PICK_MAX_TIDS);
    REQUIRE(strcmp(name_of(p.pid, NULL), "io-sock") != 0);
    int hot = p.via_pid ? p.via_pid : p.pid;
    uint64_t total = 0;
    for (int i = 0; i < nt; i++) if (t[i].pid == hot && t[i].prio >= floor) total += t[i].ran_ns;
    REQUIRE(total * 2u >= window);
    for (int k = 0; k < p.ntids; k++) {
        int found = 0;
        for (int i = 0; i < nt; i++) if (t[i].pid == p.pid && t[i].tid == p.tids[k]) found = 1;
        REQUIRE(found);
    }
    if (p.via_pid) {
        int client = 0;
        for (int i = 0; i < nt; i++) if (t[i].pid == p.pid && t[i].reply_blocked && t[i].blocked_pid == p.via_pid) client = 1;
        REQUIRE(client);
    }
    return 0;
}
