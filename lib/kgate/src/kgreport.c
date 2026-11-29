/*
 * kgreport — operator reports from kickgated's status JSON and history lines:
 * a plain-English account (kgr_why) and Prometheus/OpenMetrics text (kgr_metrics).
 * No OS calls: used by kgctl and kgwebd on QNX and unit-tested on the host.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "kgate/kgreport.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Plain-English account for an operator: what is true now, why this boot started,
 * and what Kickgate saw and did during this boot. Reads only kickgated's status and
 * its history file; the JSON is our own fixed format, so simple key lookup suffices. */

int kgr_jstr(const char *j, const char *key, char *out, size_t cap)
{
    char k[64];
    snprintf(k, sizeof k, "\"%s\":\"", key);
    const char *p = strstr(j, k);
    out[0] = '\0';
    if (p == NULL) return 0;
    p += strlen(k);
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < cap) out[i++] = *p++;
    out[i] = '\0';
    return 1;
}

long kgr_jnum(const char *j, const char *key, long dflt)
{
    char k[64];
    snprintf(k, sizeof k, "\"%s\":", key);
    const char *p = strstr(j, k);
    return p ? strtol(p + strlen(k), NULL, 10) : dflt;
}

/* "stalled":["a","b","c"] -> "a, b and c" */
void kgr_jlist(const char *j, const char *key, char *out, size_t cap)
{
    char k[64];
    snprintf(k, sizeof k, "\"%s\":[", key);
    const char *p = strstr(j, k);
    out[0] = '\0';
    if (p == NULL) return;
    p += strlen(k);
    char items[8][40];
    int n = 0;
    while (*p && *p != ']' && n < 8) {
        if (*p == '"') {
            p++;
            size_t i = 0;
            while (*p && *p != '"' && i + 1 < sizeof items[0]) items[n][i++] = *p++;
            items[n++][i] = '\0';
        }
        if (*p) p++;
    }
    size_t o = 0;
    for (int i = 0; i < n && o < cap; i++)
        o += (size_t)snprintf(out + o, cap - o, "%s%s", i == 0 ? "" : (i == n - 1 ? " and " : ", "), items[i]);
}

static void say_cause(FILE *o, const char *c)
{
    char kind[48], who[160], name[64];
    kgr_jstr(c, "cause", kind, sizeof kind);
    if (strcmp(kind, "service-stalled") == 0) {
        kgr_jlist(c, "stalled", who, sizeof who);
        if (who[0] == '\0') kgr_jstr(c, "service", who, sizeof who);
        fprintf(o, "  %s had stopped doing work and did not recover after being restarted, so Kickgate\n"
               "  stopped kicking the hardware watchdog and the watchdog reset the machine.\n", who);
        const char *cp = strstr(c, "\"culprit\":{");
        if (cp != NULL && kgr_jstr(cp, "name", name, sizeof name))
            fprintf(o, "  %s (pid %ld) was using the CPU at priority %ld, above them.\n", name, kgr_jnum(cp, "pid", 0), kgr_jnum(cp, "priority", 0));
    } else if (strcmp(kind, "watchdog-driver-unavailable") == 0) {
        fprintf(o, "  The watchdog driver stopped answering, so nothing could kick the hardware timer;\n"
               "  Kickgate saved this reason before the timer reset the machine.\n");
    } else {
        fprintf(o, "  No reason was saved: whatever stopped the kicks also stopped Kickgate from writing one\n"
               "  (for example, a program running above Kickgate's priority took the CPU).\n");
    }
}

void kgr_why(FILE *o, const char *st, char *const *lines, int n, int (*alive)(long pid))
{
    int have_status = st != NULL;
    fprintf(o, "Now\n");
    if (!have_status) {
        fprintf(o, "  kickgated is not running (/dev/kickgate is not available).\n");
    } else {
        int total = 0, bad = 0;
        char badnames[256] = "";
        for (const char *p = strstr(st, "{\"name\":\""); p != NULL; p = strstr(p + 1, "{\"name\":\"")) {
            char nm[40], rung[32];
            kgr_jstr(p, "name", nm, sizeof nm);
            kgr_jstr(p, "rung", rung, sizeof rung);
            long since = kgr_jnum(p, "since_progress_ms", 0), win = kgr_jnum(p, "window_ms", 0);
            total++;
            if (strcmp(rung, "healthy") != 0 || since > win) {
                bad++;
                size_t used = strlen(badnames);
                snprintf(badnames + used, sizeof badnames - used, "%s%s", used ? ", " : "", nm);
            }
        }
        if (bad == 0) fprintf(o, "  All %d supervised services are doing work.\n", total);
        else fprintf(o, "  %d of %d services are not doing work: %s.\n", bad, total, badnames);
        if (strstr(st, "\"kicking\":true")) fprintf(o, "  The hardware watchdog is being kicked.\n");
        else fprintf(o, "  Kickgate has stopped kicking the hardware watchdog: a reset is coming.\n");
        if (strstr(st, "\"degraded\":true"))
            fprintf(o, "  Degraded mode: the machine was reset by the watchdog %ld times in a row, so Kickgate\n"
                   "  keeps it running and keeps retrying only the failing service.\n", kgr_jnum(st, "consecutive_watchdog_resets", 0));
        const char *cp = strstr(st, "\"culprit\":{");
        if (cp != NULL) {
            char nm[64];
            kgr_jstr(cp, "name", nm, sizeof nm);
            long cpid = kgr_jnum(cp, "pid", 0);
            if (cpid > 0 && alive != NULL && alive(cpid))
                fprintf(o, "  %s (pid %ld) is still running, at priority %ld since Kickgate lowered it.\n", nm, cpid, kgr_jnum(cp, "demoted_to", 0));
            else
                fprintf(o, "  %s (pid %ld), which Kickgate lowered earlier, has since exited.\n", nm, cpid);
        }
    }
    if (n == 0) { fprintf(o, "\nNo history yet.\n"); return; }

    long boot = kgr_jnum(lines[n - 1], "boot", 0);
    int first = 0;
    int start = first;
    for (int i = n - 1; i >= first; i--) {
        const char *l = lines[i];
        if (kgr_jnum(l, "boot", -1) != boot) { start = i + 1; break; }
        start = i;
    }

    fprintf(o, "\nThis boot (%ld)\n", boot);
    int told = 0, restarts_in_episode = 0;
    for (int i = start; i < n; i++) {
        const char *l = lines[i];
        char ev[48], svc[48], who[160], act[32], nm[64], grp[48];
        kgr_jstr(l, "event", ev, sizeof ev);
        kgr_jstr(l, "service", svc, sizeof svc);
        if (strcmp(ev, "boot") == 0) {
            char prev[16];
            kgr_jstr(l, "previous_reset", prev, sizeof prev);
            if (strcmp(prev, "watchdog") == 0) {
                fprintf(o, "- Started after a hardware watchdog reset. The previous boot ended because:\n");
                const char *c = strstr(l, "\"previous_cause\":");
                say_cause(o, c ? c : "");
            } else {
                fprintf(o, "- Started normally (the previous reset was not the watchdog).\n");
            }
            told++;
        } else if (strcmp(ev, "simultaneous-stall") == 0) {
            kgr_jlist(l, "stalled", who, sizeof who);
            kgr_jstr(l, "action", act, sizeof act);
            const char *cp = strstr(l, "\"culprit\":{");
            if (cp != NULL) kgr_jstr(cp, "name", nm, sizeof nm);
            char via[64] = "";
            const char *vp = cp != NULL ? strstr(cp, "\"via_server\":{") : NULL;
            if (vp != NULL) kgr_jstr(vp, "name", via, sizeof via);
            if (strcmp(act, "stopped") == 0 && cp != NULL)
                fprintf(o, "- %s stopped doing work at the same time. %s (pid %ld) was taking the CPU again after\n"
                       "  Kickgate had lowered it once, so Kickgate paused it (SIGSTOP; resume with kill -CONT %ld).\n",
                       who, nm, kgr_jnum(cp, "pid", 0), kgr_jnum(cp, "pid", 0));
            else if (strcmp(act, "demoted") == 0 && cp != NULL && via[0])
                fprintf(o, "- %s stopped doing work at the same time. The server %s was taking the CPU on behalf of\n"
                       "  %s (pid %ld, priority %ld); Kickgate lowered that client to priority %ld, not the server.\n",
                       who, via, nm, kgr_jnum(cp, "pid", 0), kgr_jnum(cp, "priority", 0), kgr_jnum(cp, "demoted_to", 0));
            else if (strcmp(act, "demoted") == 0 && cp != NULL)
                fprintf(o, "- %s stopped doing work at the same time. %s (pid %ld) was taking the CPU at\n"
                       "  priority %ld, above them; Kickgate lowered it to priority %ld instead of restarting anything.\n",
                       who, nm, kgr_jnum(cp, "pid", 0), kgr_jnum(cp, "priority", 0), kgr_jnum(cp, "demoted_to", 0));
            else if (strcmp(act, "demote-failed") == 0 && cp != NULL)
                fprintf(o, "- %s stopped doing work at the same time. %s (pid %ld) was taking the CPU, but\n"
                       "  Kickgate could not lower its priority; it went on to restart the services.\n", who, nm, kgr_jnum(cp, "pid", 0));
            else
                fprintf(o, "- %s stopped doing work at the same time. Nothing above them was using the CPU,\n"
                       "  so Kickgate went on to restart them.\n", who);
            restarts_in_episode = 0;
            told++;
        } else if (strcmp(ev, "simultaneous-stall-cleared") == 0) {
            kgr_jlist(l, "services", who, sizeof who);
            fprintf(o, "- %s are doing work again%s.\n", who,
                   restarts_in_episode ? "" : "; nothing was restarted and the machine was not reset");
            told++;
        } else if (strcmp(ev, "restart-service") == 0) {
            fprintf(o, "- %s had stopped doing work; Kickgate restarted it (attempt %ld).\n", svc, kgr_jnum(l, "attempt", 1));
            restarts_in_episode++;
            told++;
        } else if (strcmp(ev, "restart-group") == 0) {
            kgr_jstr(l, "group", grp, sizeof grp);
            fprintf(o, "- %s was still not doing work; Kickgate restarted its whole group (%s).\n", svc, grp);
            restarts_in_episode++;
            told++;
        } else if (strcmp(ev, "recovered") == 0) {
            fprintf(o, "- %s is doing work again.\n", svc);
            told++;
        } else if (strcmp(ev, "stop-kicking") == 0) {
            kgr_jlist(l, "stalled", who, sizeof who);
            fprintf(o, "- %s still did no work after the restarts. Kickgate saved the reason and stopped\n"
                   "  kicking the hardware watchdog, so the watchdog resets the machine.\n", who[0] ? who : svc);
            told++;
        } else if (strcmp(ev, "watchdog-driver-unreachable") == 0) {
            fprintf(o, "- The watchdog driver stopped answering; Kickgate keeps trying to reach it.\n");
            told++;
        } else if (strcmp(ev, "watchdog-driver-reconnected") == 0) {
            if (strstr(l, "\"adopted_running_timer\":true"))
                fprintf(o, "- The watchdog driver was restarted and adopted the running hardware timer; kicking continued.\n");
            else
                fprintf(o, "- The watchdog driver is answering again; kicks resumed.\n");
            told++;
        } else if (strcmp(ev, "register-refused") == 0) {
            fprintf(o, "- Refused a registration as \"%s\" from pid %ld: that name is not in the configuration.\n", svc, kgr_jnum(l, "pid", 0));
            told++;
        } else if (strcmp(ev, "daemon-restart") == 0) {
            fprintf(o, "- kickgated itself was restarted; supervision continued.\n");
            told++;
        } else if (strcmp(ev, "stable") == 0) {
            fprintf(o, "- Ran healthy long enough after the watchdog resets: the reset loop is over.\n");
            told++;
        }
    }
    if (told <= 1) fprintf(o, "- Nothing else happened: no service has stopped doing work.\n");
}


/* ------------------------------------------------------------- metrics */

static void label_escape(const char *in, char *out, size_t cap)
{
    size_t o = 0;
    for (; *in && o + 2 < cap; in++) {
        if (*in == '"' || *in == '\\') out[o++] = '\\';
        else if (*in == '\n') { out[o++] = '\\'; out[o++] = 'n'; continue; }
        out[o++] = *in;
    }
    out[o] = '\0';
}

void kgr_metrics(FILE *o, const char *station, const char *st, char *const *lines, int n)
{
    char stn[96];
    label_escape(station != NULL ? station : "", stn, sizeof stn);
    fprintf(o, "# HELP kickgate_up 1 if kickgated answered.\n# TYPE kickgate_up gauge\n");
    fprintf(o, "kickgate_up{station=\"%s\"} %d\n", stn, st != NULL);
    if (st != NULL) {
        fprintf(o, "# HELP kickgate_kicking 1 while the hardware watchdog is being kicked.\n# TYPE kickgate_kicking gauge\n");
        fprintf(o, "kickgate_kicking{station=\"%s\"} %d\n", stn, strstr(st, "\"kicking\":true") != NULL);
        fprintf(o, "# HELP kickgate_degraded 1 in degraded mode (reset loop limit reached).\n# TYPE kickgate_degraded gauge\n");
        fprintf(o, "kickgate_degraded{station=\"%s\"} %d\n", stn, strstr(st, "\"degraded\":true") != NULL);
        fprintf(o, "# HELP kickgate_boot Boot number of this machine.\n# TYPE kickgate_boot gauge\n");
        fprintf(o, "kickgate_boot{station=\"%s\"} %ld\n", stn, kgr_jnum(st, "boot", 0));
        fprintf(o, "# HELP kickgate_consecutive_watchdog_resets Watchdog resets in a row before this boot.\n# TYPE kickgate_consecutive_watchdog_resets gauge\n");
        fprintf(o, "kickgate_consecutive_watchdog_resets{station=\"%s\"} %ld\n", stn, kgr_jnum(st, "consecutive_watchdog_resets", 0));
        fprintf(o, "# HELP kickgate_kicks_total Hardware watchdog kicks this boot.\n# TYPE kickgate_kicks_total counter\n");
        fprintf(o, "kickgate_kicks_total{station=\"%s\"} %ld\n", stn, kgr_jnum(st, "kicks", 0));
        fprintf(o, "# HELP kickgate_kick_failures_total Kicks the watchdog driver did not accept this boot.\n# TYPE kickgate_kick_failures_total counter\n");
        fprintf(o, "kickgate_kick_failures_total{station=\"%s\"} %ld\n", stn, kgr_jnum(st, "kick_failures", 0));

        static const char *const fam[][3] = {
            { "kickgate_service_working", "gauge", "1 if the service did work within its window and is not in an incident." },
            { "kickgate_service_rung", "gauge", "Escalation rung: 0 healthy, 1 service restart, 2 group restart, 3 hardware reset." },
            { "kickgate_service_incidents_total", "counter", "Incidents (stalls) of the service this boot." },
            { "kickgate_service_work_total", "counter", "The service's work counter as last reported." },
            { "kickgate_service_connected", "gauge", "1 while a live client is registered under the service's name." },
        };
        for (size_t f = 0; f < sizeof fam / sizeof fam[0]; f++) {
            fprintf(o, "# HELP %s %s\n# TYPE %s %s\n", fam[f][0], fam[f][2], fam[f][0], fam[f][1]);
            for (const char *p = strstr(st, "{\"name\":\""); p != NULL; p = strstr(p + 1, "{\"name\":\"")) {
                char nm[40], rung[32], svc[96];
                kgr_jstr(p, "name", nm, sizeof nm);
                kgr_jstr(p, "rung", rung, sizeof rung);
                label_escape(nm, svc, sizeof svc);
                long r = strcmp(rung, "healthy") == 0 ? 0 : strcmp(rung, "service-restart") == 0 ? 1
                       : strcmp(rung, "group-restart") == 0 ? 2 : 3;
                long v;
                switch (f) {
                case 0: v = r == 0 && kgr_jnum(p, "since_progress_ms", 0) <= kgr_jnum(p, "window_ms", 0); break;
                case 1: v = r; break;
                case 2: v = kgr_jnum(p, "incidents", 0); break;
                case 3: v = kgr_jnum(p, "work", 0); break;
                default: {
                    const char *c = strstr(p, "\"connected\":");
                    v = c != NULL && strncmp(c, "\"connected\":true", 16) == 0;
                    break;
                }
                }
                fprintf(o, "%s{station=\"%s\",service=\"%s\"} %ld\n", fam[f][0], stn, svc, v);
            }
        }
    }
    /* counted from the history file (persists across boots) */
    long demoted = 0, scans = 0, stops = 0, restarts = 0, refused = 0, paused = 0;
    for (int i = 0; i < n; i++) {
        char ev[48], act[32];
        kgr_jstr(lines[i], "event", ev, sizeof ev);
        if (strcmp(ev, "simultaneous-stall") == 0) {
            scans++;
            kgr_jstr(lines[i], "action", act, sizeof act);
            if (strcmp(act, "demoted") == 0) demoted++;
            if (strcmp(act, "stopped") == 0) paused++;
        } else if (strcmp(ev, "stop-kicking") == 0) stops++;
        else if (strcmp(ev, "restart-service") == 0 || strcmp(ev, "restart-group") == 0) restarts++;
        else if (strcmp(ev, "register-refused") == 0) refused++;
    }
    fprintf(o, "# HELP kickgate_culprit_scans_total Simultaneous stalls that triggered a culprit scan (history).\n# TYPE kickgate_culprit_scans_total counter\n");
    fprintf(o, "kickgate_culprit_scans_total{station=\"%s\"} %ld\n", stn, scans);
    fprintf(o, "# HELP kickgate_culprit_demotions_total Threads demoted for starving the services (history).\n# TYPE kickgate_culprit_demotions_total counter\n");
    fprintf(o, "kickgate_culprit_demotions_total{station=\"%s\"} %ld\n", stn, demoted);
    fprintf(o, "# HELP kickgate_culprit_pauses_total Culprits paused (SIGSTOP) after raising their priority again (history).\n# TYPE kickgate_culprit_pauses_total counter\n");
    fprintf(o, "kickgate_culprit_pauses_total{station=\"%s\"} %ld\n", stn, paused);
    fprintf(o, "# HELP kickgate_restarts_total Service and group restarts (history).\n# TYPE kickgate_restarts_total counter\n");
    fprintf(o, "kickgate_restarts_total{station=\"%s\"} %ld\n", stn, restarts);
    fprintf(o, "# HELP kickgate_reset_decisions_total Times Kickgate stopped kicking to let the watchdog reset (history).\n# TYPE kickgate_reset_decisions_total counter\n");
    fprintf(o, "kickgate_reset_decisions_total{station=\"%s\"} %ld\n", stn, stops);
    fprintf(o, "# HELP kickgate_registrations_refused_total Registrations refused for names not in the configuration (history).\n# TYPE kickgate_registrations_refused_total counter\n");
    fprintf(o, "kickgate_registrations_refused_total{station=\"%s\"} %ld\n", stn, refused);
}

/* ------------------------------------------------------------- history */

static void reverse(char **a, int i, int j)
{
    for (; i < j; i++, j--) { char *t = a[i]; a[i] = a[j]; a[j] = t; }
}

int kgr_load_lines(const char *path, char ***out, int max, long *total)
{
    *out = NULL;
    if (total != NULL) *total = 0;
    FILE *f = fopen(path, "r");
    if (f == NULL || max <= 0) { if (f) fclose(f); return 0; }
    char **ring = calloc((size_t)max, sizeof *ring);
    if (ring == NULL) { fclose(f); return 0; }
    char line[1024];
    long n = 0;
    int more = 1;
    while (more && fgets(line, sizeof line, f) != NULL) {
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] != '\n') {             /* overlong (or last) line: skip the rest */
            int c;
            do c = fgetc(f); while (c != EOF && c != '\n');
            if (c == EOF) more = 0;
        }
        free(ring[n % max]);
        ring[n % max] = strdup(line);
        n++;
    }
    fclose(f);
    if (total != NULL) *total = n;
    int count = n < max ? (int)n : max;
    if (n > max) {                       /* oldest line is at n % max: rotate it to the front */
        int k = (int)(n % max);
        reverse(ring, 0, k - 1);
        reverse(ring, k, max - 1);
        reverse(ring, 0, max - 1);
    }
    *out = ring;                         /* the first `count` entries; the rest are NULL */
    return count;
}

void kgr_free_lines(char **lines, int n)
{
    if (lines == NULL) return;
    for (int i = 0; i < n; i++) free(lines[i]);
    free(lines);
}
