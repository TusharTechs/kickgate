/* Fuzz target for the decision core (kickgated/ladder.c).
 *
 * The input is a program of events for up to 4 services: register, progress,
 * heartbeat, disconnect, time advance, evaluate, scan result. After every
 * evaluation the safety properties of the ladder are checked; a violation aborts.
 *
 * Built with libFuzzer on Linux (make fuzz), or with tests/fuzz/standalone.c anywhere. */
#include "ladder.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(c) do { if (!(c)) { fprintf(stderr, "ladder property violated: %s (line %d)\n", #c, __LINE__); abort(); } } while (0)

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    if (n < 4) return 0;
    kg_policy_t p = {
        .mode = (d[0] & 1) ? KG_MODE_HEARTBEAT : KG_MODE_PROGRESS,
        .grace_ms = 100u + (uint32_t)(d[1] % 50) * 100u,
        .svc_restarts_max = (uint32_t)(d[2] % 4),
        .degraded = (d[3] >> 1) & 1,
        .backoff_max_ms = 0,
        .starve_min = (d[3] >> 2) % 4,
    };
    kg_state_t st;
    kg_init(&st, &p, 0);
    static const char *names[4] = { "a", "b", "c", "d" };
    int nsvc = 1 + d[3] % 4;
    for (int i = 0; i < nsvc; i++) kg_add_service(&st, names[i], 500u + (uint32_t)i * 700u, 1, NULL, "g");
    uint64_t t = 0, work[4] = { 0 };
    int stopped = 0;
    for (size_t i = 4; i + 1 < n; i += 2) {
        uint8_t op = d[i], arg = d[i + 1];
        int s = arg % nsvc;
        switch (op % 7) {
        case 0: kg_on_register(&st, names[s], 0, 1, 100 + s, t); break;
        case 1: kg_on_progress(&st, s, ++work[s] + (arg >> 5), t); break;
        case 2: kg_on_heartbeat(&st, s, t); break;
        case 3: kg_on_disconnect(&st, s, t); work[s] = 0; break;
        case 4: t += (uint64_t)arg * 37u; break;
        case 5: kg_on_starvation_result(&st, arg & 1, t); break;
        default: {
            kg_action_t a[KG_MAX_SVCS * 2];
            int na = 0;
            int kick = kg_evaluate(&st, t, a, (int)(sizeof a / sizeof a[0]), &na);
            /* P1: once the decision to reset is made, it is never taken back */
            if (stopped) REQUIRE(kick == 0 && na == 0);
            /* P2: degraded mode never stops kicking */
            if (p.degraded) REQUIRE(kick == 1);
            /* P3: at most one stop decision, and it is the last action of its evaluation */
            int stops = 0;
            REQUIRE(na >= 0 && na <= (int)(sizeof a / sizeof a[0]));
            for (int k = 0; k < na; k++) {
                REQUIRE(a[k].kind >= KG_ACT_RESTART_SVC && a[k].kind <= KG_ACT_STARVATION_CLEARED);
                if (a[k].kind == KG_ACT_STOP_KICKING) { stops++; REQUIRE(k == na - 1); REQUIRE(a[k].stalled_mask != 0); }
                if (a[k].svc >= 0) REQUIRE(a[k].svc < st.nsvc);
                REQUIRE((a[k].stalled_mask >> st.nsvc) == 0);
            }
            REQUIRE(stops <= 1);
            if (stops) { REQUIRE(kick == 0); stopped = 1; }
            /* P4: rungs stay on the ladder; only a stop puts a service on the reset rung */
            for (int k = 0; k < st.nsvc; k++) {
                REQUIRE(st.svc[k].rung >= KG_RUNG_HEALTHY && st.svc[k].rung <= KG_RUNG_RESET);
                if (st.svc[k].rung == KG_RUNG_RESET) REQUIRE(st.stop_kicking);
            }
            /* P5: the scan never runs when it is switched off */
            if (p.starve_min < 2) for (int k = 0; k < na; k++) REQUIRE(a[k].kind != KG_ACT_STARVATION);
            break;
        }
        }
    }
    return 0;
}
