/* Host tests for the culprit decision (kickgated/culprit_pick.c): the cases found in
 * review and on QNX, as synthetic thread samples. Window 200 ms; services at priority 10-12. */
#include "culprit_pick.h"

#include <stdio.h>
#include <string.h>

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define MS 1000000ull
#define W (200 * MS)

static const char *names(int pid, void *ctx)
{
    (void)ctx;
    switch (pid) {
    case 100: return "logpack"; case 200: return "confd"; case 300: return "confq";
    case 400: return "io-sock"; case 500: return "devb-eide"; case 600: return "telemetry";
    default: return "station-svc";
    }
}
static const char *const PROTECT[] = { "io-sock", "devb-*", "slm", "kickgated" };
#define NP 4

static kg_thread_t th(int pid, int tid, int prio, uint64_t ran) { kg_thread_t t = { pid, tid, prio, 1, 0, 0, ran }; return t; }

static void test_single_hog(void)
{
    kg_thread_t t[] = { th(10, 1, 12, 0), th(11, 1, 11, 0), th(100, 1, 20, 196 * MS) };
    kg_pick_t p;
    CHECK(kg_pick_culprit(t, 3, 10, W, PROTECT, NP, names, NULL, &p) == 1);
    CHECK(p.pid == 100 && p.tid == 1 && p.prio == 20 && p.ntids == 1 && p.via_pid == 0);
}

static void test_fifo_threads_take_turns(void)
{
    /* three threads at 20 on one CPU: only one ran in the window; all three must be lowered */
    kg_thread_t t[] = { th(100, 1, 20, 0), th(100, 2, 20, 198 * MS), th(100, 3, 20, 0), th(10, 1, 12, 0) };
    kg_pick_t p;
    CHECK(kg_pick_culprit(t, 4, 10, W, PROTECT, NP, names, NULL, &p) == 1);
    CHECK(p.pid == 100 && p.tid == 2 && p.ntids == 3);
}

static void test_threads_split_the_cpu(void)
{
    /* four threads that each ran a quarter: no single thread passes half, the process does */
    kg_thread_t t[] = { th(100, 1, 20, 49 * MS), th(100, 2, 20, 49 * MS), th(100, 3, 20, 49 * MS), th(100, 4, 20, 49 * MS) };
    kg_pick_t p;
    CHECK(kg_pick_culprit(t, 4, 10, W, PROTECT, NP, names, NULL, &p) == 1);
    CHECK(p.pid == 100 && p.ntids == 4);
}

static void test_server_for_client(void)
{
    /* confd's worker runs at its client's priority 20; confq is REPLY-blocked on confd at 20 */
    kg_thread_t t[] = { th(200, 1, 20, 197 * MS), th(300, 1, 20, 0), th(10, 1, 12, 0) };
    t[1].reply_blocked = 1; t[1].blocked_pid = 200;
    kg_pick_t p;
    CHECK(kg_pick_culprit(t, 3, 10, W, PROTECT, NP, names, NULL, &p) == 1);
    CHECK(p.pid == 300 && p.via_pid == 200 && p.ntids == 1 && p.tid == 1);
}

static void test_blocked_client_at_other_priority_is_not_blamed(void)
{
    /* a low-priority client waiting on a server that hogs at its own priority */
    kg_thread_t t[] = { th(200, 1, 20, 197 * MS), th(300, 1, 5, 0) };
    t[1].reply_blocked = 1; t[1].blocked_pid = 200;
    kg_pick_t p;
    CHECK(kg_pick_culprit(t, 2, 10, W, PROTECT, NP, names, NULL, &p) == 1);
    CHECK(p.pid == 200 && p.via_pid == 0);
}

static void test_protected_servers_are_skipped(void)
{
    kg_thread_t t[] = { th(400, 1, 21, 150 * MS), th(100, 1, 20, 0) };
    kg_pick_t p;
    CHECK(kg_pick_culprit(t, 2, 10, W, PROTECT, NP, names, NULL, &p) == 0);
    kg_thread_t u[] = { th(500, 1, 21, 120 * MS), th(100, 1, 20, 110 * MS) };
    CHECK(kg_pick_culprit(u, 2, 10, W, PROTECT, NP, names, NULL, &p) == 1);   /* devb-* skipped, logpack chosen */
    CHECK(p.pid == 100);
}

static void test_busy_but_fair_is_not_a_culprit(void)
{
    kg_thread_t t[] = { th(600, 1, 25, 60 * MS), th(10, 1, 12, 40 * MS) };
    kg_pick_t p;
    CHECK(kg_pick_culprit(t, 2, 10, W, PROTECT, NP, names, NULL, &p) == 0);
}

static void test_below_the_services_is_ignored(void)
{
    kg_thread_t t[] = { th(100, 1, 5, 199 * MS) };
    kg_pick_t p;
    CHECK(kg_pick_culprit(t, 1, 10, W, PROTECT, NP, names, NULL, &p) == 0);
}

static void test_name_patterns(void)
{
    CHECK(kg_name_matches("devb-*", "devb-eide"));
    CHECK(kg_name_matches("slm", "slm"));
    CHECK(!kg_name_matches("slm", "slmctl"));
    CHECK(!kg_name_matches("pci-server*", "pci"));
}

int main(void)
{
    test_single_hog();
    test_fifo_threads_take_turns();
    test_threads_split_the_cpu();
    test_server_for_client();
    test_blocked_client_at_other_priority_is_not_blamed();
    test_protected_servers_are_skipped();
    test_busy_but_fair_is_not_a_culprit();
    test_below_the_services_is_ignored();
    test_name_patterns();
    printf("culprit: %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
