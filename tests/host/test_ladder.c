/* Host unit tests for the Kickgate decision core. cc -std=c11 -I kickgated tests/host/test_ladder.c kickgated/ladder.c */
#include "ladder.h"

#include <stdio.h>
#include <string.h>

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static kg_policy_t policy(kg_mode_t m, int degraded)
{
    kg_policy_t p = { .mode = m, .grace_ms = 1000, .svc_restarts_max = 2, .degraded = degraded };
    return p;
}

/* run evaluate at time t, return kick and the first action kind (0 if none) */
static int step(kg_state_t *st, uint64_t t, int *kind, int *nact)
{
    kg_action_t a[8];
    int n = 0;
    int kick = kg_evaluate(st, t, a, 8, &n);
    *kind = n > 0 ? (int)a[0].kind : 0;
    if (nact) *nact = n;
    return kick;
}

static void test_healthy_service_keeps_kicking(void)
{
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    kg_init(&st, &p, 0);
    int s = kg_add_service(&st, "uplink", 2000, 1, NULL, "station");
    kg_on_register(&st, "uplink", 2000, 1, 100, 0);
    int kind, n;
    for (uint64_t t = 500; t <= 20000; t += 500) {
        kg_on_progress(&st, s, t / 500, t);
        CHECK(step(&st, t, &kind, &n) == 1);
        CHECK(n == 0);
    }
}

static void test_livelock_escalates_to_reset(void)
{
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    kg_init(&st, &p, 0);
    int s = kg_add_service(&st, "uplink", 2000, 1, NULL, "station");
    kg_on_register(&st, "uplink", 2000, 1, 100, 0);
    kg_on_progress(&st, s, 1, 1000);
    int kind;
    /* heartbeats keep coming, work stops at t=1000 */
    uint64_t t = 1000;
    int restarts = 0, group = 0, stop = 0, kick = 1;
    for (; t <= 30000 && kick; t += 500) {
        kg_on_heartbeat(&st, s, t);
        kick = step(&st, t, &kind, NULL);
        if (kind == KG_ACT_RESTART_SVC) restarts++;
        if (kind == KG_ACT_RESTART_GROUP) group++;
        if (kind == KG_ACT_STOP_KICKING) stop++;
    }
    CHECK(restarts == 2);
    CHECK(group == 1);
    CHECK(stop == 1);
    CHECK(kick == 0);
    CHECK(st.svc[s].rung == KG_RUNG_RESET);
    /* first restart only after the window expired (stall > 2000 ms) */
}

static void test_first_action_waits_for_window(void)
{
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    kg_init(&st, &p, 0);
    int s = kg_add_service(&st, "uplink", 2000, 1, NULL, NULL);
    kg_on_register(&st, "uplink", 2000, 1, 100, 0);
    kg_on_progress(&st, s, 1, 0);
    int kind;
    step(&st, 2000, &kind, NULL); CHECK(kind == 0);
    step(&st, 2500, &kind, NULL); CHECK(kind == KG_ACT_RESTART_SVC);
}

static void test_recovery_resets_ladder(void)
{
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    kg_init(&st, &p, 0);
    int s = kg_add_service(&st, "uplink", 2000, 1, NULL, NULL);
    kg_on_register(&st, "uplink", 2000, 1, 100, 0);
    kg_on_progress(&st, s, 1, 0);
    int kind;
    step(&st, 2500, &kind, NULL); CHECK(kind == KG_ACT_RESTART_SVC);
    /* restarted instance registers and works */
    kg_on_disconnect(&st, s, 2600);
    kg_on_register(&st, "uplink", 2000, 1, 101, 3000);
    kg_on_progress(&st, s, 1, 3200);
    CHECK(step(&st, 3500, &kind, NULL) == 1); CHECK(kind == KG_ACT_RECOVERED);
    CHECK(st.svc[s].rung == KG_RUNG_HEALTHY);
    CHECK(st.svc[s].incidents == 1);
}

static void test_heartbeat_mode_misses_livelock(void)
{
    /* the baseline: liveness-only supervision never acts on a livelock */
    kg_state_t st; kg_policy_t p = policy(KG_MODE_HEARTBEAT, 0);
    kg_init(&st, &p, 0);
    int s = kg_add_service(&st, "uplink", 2000, 1, NULL, NULL);
    kg_on_register(&st, "uplink", 2000, 1, 100, 0);
    kg_on_progress(&st, s, 1, 0);
    int kind, n, acted = 0;
    for (uint64_t t = 500; t <= 60000; t += 500) {
        kg_on_heartbeat(&st, s, t);
        CHECK(step(&st, t, &kind, &n) == 1);
        acted += n;
    }
    CHECK(acted == 0);
}

static void test_degraded_never_stops_kicking(void)
{
    /* after the boot-loop limit: never stop kicking, restart only the failing service,
     * with growing gaps; the group is restarted once (rung 2) and then left alone */
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 1);
    kg_init(&st, &p, 0);
    kg_add_service(&st, "uplink", 2000, 1, NULL, "station");
    kg_on_register(&st, "uplink", 2000, 1, 100, 0);
    int kind, group = 0, svc_after_group = 0;
    uint64_t last_restart = 0, prev_gap = 0;
    int gaps_grew = 1;
    for (uint64_t t = 500; t <= 600000; t += 500) {
        CHECK(step(&st, t, &kind, NULL) == 1);
        CHECK(kind != KG_ACT_STOP_KICKING);
        if (kind == KG_ACT_RESTART_GROUP) group++;
        if (kind == KG_ACT_RESTART_SVC && group > 0) {
            svc_after_group++;
            if (last_restart) {
                uint64_t gap = t - last_restart;
                if (prev_gap && gap < prev_gap && gap < 60000) gaps_grew = 0;
                prev_gap = gap;
            }
            last_restart = t;
        }
    }
    CHECK(group == 1);
    CHECK(svc_after_group >= 5);
    CHECK(gaps_grew);
    CHECK(prev_gap <= 61000);
}

static void test_never_registered_critical_service_escalates(void)
{
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    kg_init(&st, &p, 0);
    kg_add_service(&st, "writer", 3000, 1, NULL, NULL);
    int kind, seen = 0;
    for (uint64_t t = 500; t <= 6000; t += 500) { step(&st, t, &kind, NULL); if (kind == KG_ACT_RESTART_SVC) seen++; }
    CHECK(seen >= 1);
}

static void test_noncritical_ignored(void)
{
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    kg_init(&st, &p, 0);
    kg_add_service(&st, "logger", 1000, 0, NULL, NULL);
    int kind, n;
    for (uint64_t t = 500; t <= 30000; t += 500) { CHECK(step(&st, t, &kind, &n) == 1); CHECK(n == 0); }
}

static void test_work_counter_must_advance(void)
{
    /* repeating the same counter value is not progress */
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    kg_init(&st, &p, 0);
    int s = kg_add_service(&st, "sampler", 2000, 1, NULL, NULL);
    kg_on_register(&st, "sampler", 2000, 1, 100, 0);
    kg_on_progress(&st, s, 5, 100);
    int kind = 0, acted = 0;
    for (uint64_t t = 500; t <= 4000; t += 500) { kg_on_progress(&st, s, 5, t); step(&st, t, &kind, NULL); if (kind == KG_ACT_RESTART_SVC) acted = 1; }
    CHECK(acted == 1);
}

static void test_restarted_instance_without_work_escalates(void)
{
    /* sticky fault: every restarted instance registers but never completes work */
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    kg_init(&st, &p, 0);
    int s = kg_add_service(&st, "uplink", 3000, 1, NULL, "station");
    kg_on_register(&st, "uplink", 3000, 1, 100, 0);
    kg_on_progress(&st, s, 1, 500);
    int kind, kick = 1, restarts = 0, group = 0, stop = 0, recovered = 0, pid = 101;
    for (uint64_t t = 1000; t <= 60000 && kick; t += 500) {
        kg_on_heartbeat(&st, s, t);
        kick = step(&st, t, &kind, NULL);
        if (kind == KG_ACT_RESTART_SVC || kind == KG_ACT_RESTART_GROUP) {
            /* the supervisor restarts it: old client disconnects, new one registers */
            kg_on_disconnect(&st, s, t + 5);
            kg_on_register(&st, "uplink", 3000, 1, pid++, t + 10);
        }
        if (kind == KG_ACT_RESTART_SVC) restarts++;
        if (kind == KG_ACT_RESTART_GROUP) group++;
        if (kind == KG_ACT_STOP_KICKING) stop++;
        if (kind == KG_ACT_RECOVERED) recovered++;
    }
    CHECK(recovered == 0);
    CHECK(restarts == 2);
    CHECK(group == 1);
    CHECK(stop == 1);
    CHECK(kick == 0);
}

static void test_restarted_instance_with_work_recovers(void)
{
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    kg_init(&st, &p, 0);
    int s = kg_add_service(&st, "uplink", 3000, 1, NULL, NULL);
    kg_on_register(&st, "uplink", 3000, 1, 100, 0);
    kg_on_progress(&st, s, 1, 500);
    int kind, recovered = 0, restarts = 0;
    uint64_t restarted_at = 0;
    for (uint64_t t = 1000; t <= 20000; t += 500) {
        if (restarted_at && t > restarted_at + 500) kg_on_progress(&st, s, (t - restarted_at) / 100, t);
        step(&st, t, &kind, NULL);
        if (kind == KG_ACT_RESTART_SVC) { restarts++; kg_on_disconnect(&st, s, t + 5); kg_on_register(&st, "uplink", 3000, 1, 101, t + 10); restarted_at = t; }
        if (kind == KG_ACT_RECOVERED) recovered++;
    }
    CHECK(restarts == 1);
    CHECK(recovered == 1);
    CHECK(st.svc[s].rung == KG_RUNG_HEALTHY);
}

/* three services, all stop working at t=1000 (a CPU hog above them) */
static void starve_setup(kg_state_t *st, int *ids)
{
    kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    p.starve_min = 2;
    kg_init(st, &p, 0);
    const char *names[3] = { "sampler", "uplink", "writer" };
    for (int i = 0; i < 3; i++) {
        ids[i] = kg_add_service(st, names[i], 2000, 1, NULL, "station");
        kg_on_register(st, names[i], 2000, 1, 100 + i, 0);
        kg_on_progress(st, ids[i], 1, 1000);
    }
}

static void test_simultaneous_stall_asks_for_culprit_scan_first(void)
{
    kg_state_t st; int id[3];
    starve_setup(&st, id);
    kg_action_t a[8]; int n, scans = 0, restarts_before_scan = 0;
    for (uint64_t t = 1500; t <= 4000; t += 500) {
        kg_evaluate(&st, t, a, 8, &n);
        for (int k = 0; k < n; k++) {
            if (a[k].kind == KG_ACT_STARVATION) { scans++; CHECK(a[k].stalled_mask == 0x7u); }
            if (a[k].kind == KG_ACT_RESTART_SVC && scans == 0) restarts_before_scan++;
        }
    }
    CHECK(scans == 1);
    CHECK(restarts_before_scan == 0);
}

static void test_demotion_that_works_avoids_restarts(void)
{
    kg_state_t st; int id[3];
    starve_setup(&st, id);
    kg_action_t a[8]; int n, restarts = 0, cleared = 0, kick = 1;
    uint64_t demoted_at = 0;
    for (uint64_t t = 1500; t <= 30000; t += 250) {
        if (demoted_at && t > demoted_at) for (int i = 0; i < 3; i++) kg_on_progress(&st, id[i], t, t);
        kick &= kg_evaluate(&st, t, a, 8, &n);
        for (int k = 0; k < n; k++) {
            if (a[k].kind == KG_ACT_STARVATION) { kg_on_starvation_result(&st, 1, t); demoted_at = t; }
            if (a[k].kind == KG_ACT_RESTART_SVC || a[k].kind == KG_ACT_RESTART_GROUP) restarts++;
            if (a[k].kind == KG_ACT_STARVATION_CLEARED) { cleared++; CHECK(a[k].stalled_mask == 0x7u); }
        }
    }
    CHECK(demoted_at != 0);
    CHECK(restarts == 0);
    CHECK(cleared == 1);
    CHECK(kick == 1);
    CHECK(st.starve_mask == 0);
}

static void test_no_culprit_escalates_without_waiting(void)
{
    kg_state_t st; int id[3];
    starve_setup(&st, id);
    kg_action_t a[8]; int n;
    uint64_t scan_at = 0, first_restart = 0;
    for (uint64_t t = 1500; t <= 8000 && !first_restart; t += 250) {
        kg_evaluate(&st, t, a, 8, &n);
        for (int k = 0; k < n; k++) {
            if (a[k].kind == KG_ACT_STARVATION) { kg_on_starvation_result(&st, 0, t); scan_at = t; }
            if (a[k].kind == KG_ACT_RESTART_SVC && !first_restart) first_restart = t;
        }
    }
    CHECK(scan_at != 0);
    CHECK(first_restart == scan_at + 250);
}

static void test_failed_demotion_ends_in_one_stop_listing_all(void)
{
    kg_state_t st; int id[3];
    starve_setup(&st, id);
    kg_action_t a[16]; int n, scans = 0, stops = 0, kick = 1;
    uint32_t mask = 0;
    for (uint64_t t = 1500; t <= 60000; t += 250) {
        int k1 = kg_evaluate(&st, t, a, 16, &n);
        kick &= k1;
        for (int k = 0; k < n; k++) {
            if (a[k].kind == KG_ACT_STARVATION) { scans++; kg_on_starvation_result(&st, 1, t); }
            if (a[k].kind == KG_ACT_STOP_KICKING) { stops++; mask = a[k].stalled_mask; }
        }
    }
    CHECK(scans == 1);
    CHECK(stops == 1);
    CHECK(mask == 0x7u);
    CHECK(kick == 0);
}

/* the demo station: different windows and work intervals, so the services cross their
 * windows in different ticks; the scan must still come before the first restart */
static void test_staggered_windows_still_scan_first(void)
{
    kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    p.starve_min = 2; p.grace_ms = 3000;
    kg_state_t st; kg_init(&st, &p, 0);
    const char *nm[3] = { "sampler", "uplink", "writer" };
    uint32_t win[3] = { 2000, 3000, 3000 }, every[3] = { 100, 500, 250 };
    int id[3];
    for (int i = 0; i < 3; i++) { id[i] = kg_add_service(&st, nm[i], win[i], 1, NULL, "station"); kg_on_register(&st, nm[i], win[i], 1, 100 + i, 0); }
    kg_action_t a[8]; int n, scans = 0, restarts_before = 0;
    uint32_t mask = 0;
    for (uint64_t t = 50; t <= 20000; t += 50) {
        for (int i = 0; i < 3; i++) if (t < 10000 && t % every[i] == 0) kg_on_progress(&st, id[i], t, t);  /* hog from 10 s */
        if (t % 500) continue;
        kg_evaluate(&st, t, a, 8, &n);
        for (int k = 0; k < n; k++) {
            if (a[k].kind == KG_ACT_STARVATION) { scans++; mask = a[k].stalled_mask; kg_on_starvation_result(&st, 1, t); }
            if ((a[k].kind == KG_ACT_RESTART_SVC || a[k].kind == KG_ACT_RESTART_GROUP) && scans == 0) restarts_before++;
        }
    }
    CHECK(scans == 1);
    CHECK(restarts_before == 0);
    CHECK(mask == 0x7u);
}

static void test_single_stall_never_scans(void)
{
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    p.starve_min = 2;
    kg_init(&st, &p, 0);
    int a1 = kg_add_service(&st, "sampler", 2000, 1, NULL, "station");
    int a2 = kg_add_service(&st, "uplink", 2000, 1, NULL, "station");
    kg_on_register(&st, "sampler", 2000, 1, 100, 0);
    kg_on_register(&st, "uplink", 2000, 1, 101, 0);
    kg_action_t a[8]; int n, scans = 0, restarts = 0;
    for (uint64_t t = 500; t <= 20000; t += 250) {
        kg_on_progress(&st, a1, t, t);                 /* sampler keeps working */
        if (t <= 1000) kg_on_progress(&st, a2, t, t);  /* uplink livelocks */
        kg_evaluate(&st, t, a, 8, &n);
        for (int k = 0; k < n; k++) {
            if (a[k].kind == KG_ACT_STARVATION) scans++;
            if (a[k].kind == KG_ACT_RESTART_SVC) { restarts++; CHECK(a[k].svc == a2); }
        }
    }
    CHECK(scans == 0);
    CHECK(restarts >= 1);
}

static void test_scan_disabled_by_default(void)
{
    kg_state_t st; kg_policy_t p = policy(KG_MODE_PROGRESS, 0);
    kg_init(&st, &p, 0);
    for (int i = 0; i < 3; i++) {
        char nm[16]; snprintf(nm, sizeof nm, "s%d", i);
        kg_add_service(&st, nm, 2000, 1, NULL, "g");
        kg_on_register(&st, nm, 2000, 1, 100 + i, 0);
    }
    kg_action_t a[8]; int n, scans = 0;
    for (uint64_t t = 500; t <= 10000; t += 250) {
        kg_evaluate(&st, t, a, 8, &n);
        for (int k = 0; k < n; k++) if (a[k].kind == KG_ACT_STARVATION) scans++;
    }
    CHECK(scans == 0);
}

int main(void)
{
    test_healthy_service_keeps_kicking();
    test_livelock_escalates_to_reset();
    test_first_action_waits_for_window();
    test_recovery_resets_ladder();
    test_heartbeat_mode_misses_livelock();
    test_degraded_never_stops_kicking();
    test_never_registered_critical_service_escalates();
    test_noncritical_ignored();
    test_work_counter_must_advance();
    test_restarted_instance_without_work_escalates();
    test_restarted_instance_with_work_recovers();
    test_simultaneous_stall_asks_for_culprit_scan_first();
    test_demotion_that_works_avoids_restarts();
    test_no_culprit_escalates_without_waiting();
    test_failed_demotion_ends_in_one_stop_listing_all();
    test_staggered_windows_still_scan_first();
    test_single_stall_never_scans();
    test_scan_disabled_by_default();
    printf("%d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
