/* Host tests for kgreport (plain-English account, metrics, history loading). */
#include "kgate/kgreport.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const char *STATUS =
    "{\"boot\":4,\"mode\":\"progress\",\"degraded\":true,\"kicking\":true,\"kicks\":120,\"kick_failures\":2,"
    "\"consecutive_watchdog_resets\":3,\"services\":["
    "{\"name\":\"sampler\",\"pid\":11,\"connected\":true,\"critical\":true,\"window_ms\":2000,\"since_progress_ms\":40,\"work\":900,\"rung\":\"healthy\",\"incidents\":0},"
    "{\"name\":\"uplink\",\"pid\":12,\"connected\":false,\"critical\":true,\"window_ms\":3000,\"since_progress_ms\":9000,\"work\":0,\"rung\":\"group-restart\",\"incidents\":2}],"
    "\"culprit\":{\"pid\":77,\"tid\":1,\"name\":\"hog\",\"priority\":20,\"ran_ms\":200,\"window_ms\":203,\"demoted_to\":1}}";

static char *LINES[] = {
    "{\"boot\":3,\"event\":\"boot\",\"previous_reset\":\"other\"}\n",
    "{\"boot\":3,\"event\":\"stop-kicking\",\"service\":\"uplink\",\"stalled\":[\"uplink\"]}\n",
    "{\"boot\":4,\"event\":\"boot\",\"previous_reset\":\"watchdog\",\"consecutive_watchdog_resets\":3,\"degraded\":true,"
    "\"previous_cause\":{\"cause\":\"service-stalled\",\"service\":\"uplink\",\"stalled\":[\"uplink\"],\"culprit\":null,\"boot\":3}}\n",
    "{\"boot\":4,\"event\":\"simultaneous-stall\",\"stalled\":[\"sampler\",\"uplink\",\"writer\"],"
    "\"culprit\":{\"pid\":77,\"tid\":1,\"name\":\"hog\",\"priority\":20,\"ran_ms\":200,\"window_ms\":203,\"demoted_to\":1},\"action\":\"demoted\"}\n",
    "{\"boot\":4,\"event\":\"simultaneous-stall-cleared\",\"services\":[\"sampler\",\"uplink\",\"writer\"]}\n",
    "{\"boot\":4,\"event\":\"restart-service\",\"service\":\"uplink\",\"attempt\":1}\n",
    "{\"boot\":4,\"event\":\"register-refused\",\"service\":\"intruder\",\"pid\":99}\n",
};

static char *render_why(const char *st, char **lines, int n, int (*alive)(long))
{
    char *buf = NULL; size_t len = 0;
    FILE *o = open_memstream(&buf, &len);
    kgr_why(o, st, lines, n, alive);
    fclose(o);
    return buf;
}

static int dead(long pid) { (void)pid; return 0; }
static int live(long pid) { (void)pid; return 1; }

static void test_why(void)
{
    char *w = render_why(STATUS, LINES, 7, live);
    CHECK(strstr(w, "1 of 2 services are not doing work: uplink.") != NULL);
    CHECK(strstr(w, "Degraded mode") != NULL);
    CHECK(strstr(w, "hog (pid 77) is still running, at priority 1") != NULL);
    CHECK(strstr(w, "This boot (4)") != NULL);
    CHECK(strstr(w, "Started after a hardware watchdog reset") != NULL);
    CHECK(strstr(w, "uplink had stopped doing work and did not recover") != NULL);
    CHECK(strstr(w, "sampler, uplink and writer stopped doing work at the same time. hog (pid 77)") != NULL);
    CHECK(strstr(w, "nothing was restarted and the machine was not reset") != NULL);
    CHECK(strstr(w, "Refused a registration as \"intruder\"") != NULL);
    CHECK(strstr(w, "stop-kicking") == NULL);                 /* boot 3 events are not this boot */
    free(w);
    w = render_why(STATUS, LINES, 7, dead);
    CHECK(strstr(w, "has since exited") != NULL);
    free(w);
    w = render_why(NULL, NULL, 0, NULL);
    CHECK(strstr(w, "kickgated is not running") != NULL);
    CHECK(strstr(w, "No history yet") != NULL);
    free(w);
}

static void test_metrics(void)
{
    char *buf = NULL; size_t len = 0;
    FILE *o = open_memstream(&buf, &len);
    kgr_metrics(o, "mast-\"7\"", STATUS, LINES, 7);
    fclose(o);
    CHECK(strstr(buf, "kickgate_up{station=\"mast-\\\"7\\\"\"} 1\n") != NULL);   /* label escaped */
    CHECK(strstr(buf, "kickgate_degraded{station=\"mast-\\\"7\\\"\"} 1\n") != NULL);
    CHECK(strstr(buf, "kickgate_kicks_total{station=\"mast-\\\"7\\\"\"} 120\n") != NULL);
    CHECK(strstr(buf, "service=\"sampler\"} 1\n") != NULL);
    CHECK(strstr(buf, "kickgate_service_rung{station=\"mast-\\\"7\\\"\",service=\"uplink\"} 2\n") != NULL);
    CHECK(strstr(buf, "kickgate_service_working{station=\"mast-\\\"7\\\"\",service=\"uplink\"} 0\n") != NULL);
    CHECK(strstr(buf, "kickgate_service_connected{station=\"mast-\\\"7\\\"\",service=\"uplink\"} 0\n") != NULL);
    CHECK(strstr(buf, "kickgate_culprit_demotions_total{station=\"mast-\\\"7\\\"\"} 1\n") != NULL);
    CHECK(strstr(buf, "kickgate_reset_decisions_total{station=\"mast-\\\"7\\\"\"} 1\n") != NULL);
    CHECK(strstr(buf, "kickgate_registrations_refused_total{station=\"mast-\\\"7\\\"\"} 1\n") != NULL);
    /* every sample line belongs to a family declared with # TYPE */
    int types = 0;
    for (char *p = buf; (p = strstr(p, "# TYPE ")) != NULL; p++) types++;
    CHECK(types == 18);
    free(buf);
    buf = NULL;
    o = open_memstream(&buf, &len);
    kgr_metrics(o, "s", NULL, NULL, 0);
    fclose(o);
    CHECK(strstr(buf, "kickgate_up{station=\"s\"} 0\n") != NULL);
    free(buf);
}

static void test_load_lines(void)
{
    char path[] = "/tmp/kgreport-test-XXXXXX";
    int fd = mkstemp(path);
    FILE *f = fdopen(fd, "w");
    for (int i = 0; i < 10; i++) fprintf(f, "{\"i\":%d}\n", i);
    char big[3000]; memset(big, 'x', sizeof big - 1); big[sizeof big - 1] = '\0';
    fprintf(f, "{\"big\":\"%s\"}\n{\"i\":10}\n", big);       /* an overlong line */
    fclose(f);
    char **lines; long total = 0;
    int n = kgr_load_lines(path, &lines, 3, &total);
    CHECK(n == 3);
    CHECK(strncmp(lines[n - 1], "{\"i\":10}", 8) == 0);      /* newest last, overlong line not split */
    CHECK(strncmp(lines[0], "{\"i\":9}", 7) == 0);
    kgr_free_lines(lines, n);
    n = kgr_load_lines(path, &lines, 100, &total);
    CHECK(n == 12 && total == 12);
    kgr_free_lines(lines, n);
    n = kgr_load_lines("/no/such/file", &lines, 10, &total);
    CHECK(n == 0 && total == 0);
    unlink(path);
}

int main(void)
{
    test_why();
    test_metrics();
    test_load_lines();
    printf("report: %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
