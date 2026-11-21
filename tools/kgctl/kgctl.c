/*
 * kgctl — operator and test tool for Kickgate.
 *
 *   kgctl status                         current supervision state (JSON)
 *   kgctl history [n]                    last n events from the durable history
 *   kgctl why                            plain-English account: now, this boot, what was done
 *   kgctl cause                          the reset cause (this boot's, else the previous boot's)
 *   kgctl inject <service> livelock|wedge|crash
 *   kgctl crashloop <service> <n>        crash the service at its next n starts
 *   kgctl fault <service> livelock|wedge sticky|persistent
 *                                        fault applied at every start (sticky: until reboot;
 *                                        persistent: across reboots)
 *   kgctl clear <service>                remove sticky and persistent faults
 *   kgctl hog <priority> <seconds>       burn CPU at a SCHED_FIFO priority
 *   kgctl work [svc...]                  work counters published by the services
 *                                        (independent of kickgated)
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "kgate/kgate.h"

static const char *dir = "/data/kickgate";

static int cat(const char *path)
{
    FILE *f = fopen(path, "r");
    if (f == NULL) { fprintf(stderr, "kgctl: %s: %s\n", path, strerror(errno)); return 1; }
    char buf[1024];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) fwrite(buf, 1, n, stdout);
    fclose(f);
    return 0;
}

static int read_status(char *buf, size_t cap)
{
    int fd = open(KG_PATH, O_RDONLY);
    if (fd < 0) return -1;
    size_t off = 0;
    ssize_t n;
    while (off + 1 < cap && (n = read(fd, buf + off, cap - 1 - off)) > 0) off += (size_t)n;
    buf[off] = '\0';
    close(fd);
    return 0;
}

static int pid_of(const char *svc)
{
    char buf[4096], key[64];
    if (read_status(buf, sizeof buf) != 0) return -1;
    snprintf(key, sizeof key, "\"name\":\"%s\",\"pid\":", svc);
    char *p = strstr(buf, key);
    return p ? atoi(p + strlen(key)) : -1;
}


/* ------------------------------------------------------------ kgctl why
 * Plain-English account for an operator: what is true now, why this boot started,
 * and what Kickgate saw and did during this boot. Reads only kickgated's status and
 * its history file; the JSON is our own fixed format, so simple key lookup suffices. */

static int jstr(const char *j, const char *key, char *out, size_t cap)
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

static long jnum(const char *j, const char *key, long dflt)
{
    char k[64];
    snprintf(k, sizeof k, "\"%s\":", key);
    const char *p = strstr(j, k);
    return p ? strtol(p + strlen(k), NULL, 10) : dflt;
}

/* "stalled":["a","b","c"] -> "a, b and c" */
static void jlist(const char *j, const char *key, char *out, size_t cap)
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

static void say_cause(const char *c)
{
    char kind[48], who[160], name[64];
    jstr(c, "cause", kind, sizeof kind);
    if (strcmp(kind, "service-stalled") == 0) {
        jlist(c, "stalled", who, sizeof who);
        if (who[0] == '\0') jstr(c, "service", who, sizeof who);
        printf("  %s had stopped doing work and did not recover after being restarted, so Kickgate\n"
               "  stopped kicking the hardware watchdog and the watchdog reset the machine.\n", who);
        const char *cp = strstr(c, "\"culprit\":{");
        if (cp != NULL && jstr(cp, "name", name, sizeof name))
            printf("  %s (pid %ld) was using the CPU at priority %ld, above them.\n", name, jnum(cp, "pid", 0), jnum(cp, "priority", 0));
    } else if (strcmp(kind, "watchdog-driver-unavailable") == 0) {
        printf("  The watchdog driver stopped answering, so nothing could kick the hardware timer;\n"
               "  Kickgate saved this reason before the timer reset the machine.\n");
    } else {
        printf("  No reason was saved: whatever stopped the kicks also stopped Kickgate from writing one\n"
               "  (for example, a program running above Kickgate's priority took the CPU).\n");
    }
}

static int why(void)
{
    char st[4096];
    int have_status = read_status(st, sizeof st) == 0;
    char path[200];
    snprintf(path, sizeof path, "%s/history.jsonl", dir);
    FILE *f = fopen(path, "r");
    enum { N = 512 };
    static char *lines[N];
    int n = 0;
    if (f != NULL) {
        char line[1024];
        while (fgets(line, sizeof line, f)) { free(lines[n % N]); lines[n % N] = strdup(line); n++; }
        fclose(f);
    }

    printf("Now\n");
    if (!have_status) {
        printf("  kickgated is not running (%s is not available).\n", KG_PATH);
    } else {
        int total = 0, bad = 0;
        char badnames[256] = "";
        for (const char *p = strstr(st, "{\"name\":\""); p != NULL; p = strstr(p + 1, "{\"name\":\"")) {
            char nm[40], rung[32];
            jstr(p, "name", nm, sizeof nm);
            jstr(p, "rung", rung, sizeof rung);
            long since = jnum(p, "since_progress_ms", 0), win = jnum(p, "window_ms", 0);
            total++;
            if (strcmp(rung, "healthy") != 0 || since > win) {
                bad++;
                size_t o = strlen(badnames);
                snprintf(badnames + o, sizeof badnames - o, "%s%s", o ? ", " : "", nm);
            }
        }
        if (bad == 0) printf("  All %d supervised services are doing work.\n", total);
        else printf("  %d of %d services are not doing work: %s.\n", bad, total, badnames);
        if (strstr(st, "\"kicking\":true")) printf("  The hardware watchdog is being kicked.\n");
        else printf("  Kickgate has stopped kicking the hardware watchdog: a reset is coming.\n");
        if (strstr(st, "\"degraded\":true"))
            printf("  Degraded mode: the machine was reset by the watchdog %ld times in a row, so Kickgate\n"
                   "  keeps it running and keeps retrying only the failing service.\n", jnum(st, "consecutive_watchdog_resets", 0));
        const char *cp = strstr(st, "\"culprit\":{");
        if (cp != NULL) {
            char nm[64];
            jstr(cp, "name", nm, sizeof nm);
            long cpid = jnum(cp, "pid", 0);
            if (cpid > 0 && kill((pid_t)cpid, 0) == 0)
                printf("  %s (pid %ld) is still running, at priority %ld since Kickgate lowered it.\n", nm, cpid, jnum(cp, "demoted_to", 0));
            else
                printf("  %s (pid %ld), which Kickgate lowered earlier, has since exited.\n", nm, cpid);
        }
    }
    if (n == 0) { printf("\nNo history yet (%s).\n", path); return 0; }

    long boot = jnum(lines[(n - 1) % N], "boot", 0);
    int first = n > N ? n - N : 0;
    int start = first;
    for (int i = n - 1; i >= first; i--) {
        const char *l = lines[i % N];
        if (jnum(l, "boot", -1) != boot) { start = i + 1; break; }
        start = i;
    }

    printf("\nThis boot (%ld)\n", boot);
    int told = 0, restarts_in_episode = 0;
    for (int i = start; i < n; i++) {
        const char *l = lines[i % N];
        char ev[48], svc[48], who[160], act[32], nm[64], grp[48];
        jstr(l, "event", ev, sizeof ev);
        jstr(l, "service", svc, sizeof svc);
        if (strcmp(ev, "boot") == 0) {
            char prev[16];
            jstr(l, "previous_reset", prev, sizeof prev);
            if (strcmp(prev, "watchdog") == 0) {
                printf("- Started after a hardware watchdog reset. The previous boot ended because:\n");
                const char *c = strstr(l, "\"previous_cause\":");
                say_cause(c ? c : "");
            } else {
                printf("- Started normally (the previous reset was not the watchdog).\n");
            }
            told++;
        } else if (strcmp(ev, "simultaneous-stall") == 0) {
            jlist(l, "stalled", who, sizeof who);
            jstr(l, "action", act, sizeof act);
            const char *cp = strstr(l, "\"culprit\":{");
            if (cp != NULL) jstr(cp, "name", nm, sizeof nm);
            if (strcmp(act, "demoted") == 0 && cp != NULL)
                printf("- %s stopped doing work at the same time. %s (pid %ld) was taking the CPU at\n"
                       "  priority %ld, above them; Kickgate lowered it to priority %ld instead of restarting anything.\n",
                       who, nm, jnum(cp, "pid", 0), jnum(cp, "priority", 0), jnum(cp, "demoted_to", 0));
            else if (strcmp(act, "demote-failed") == 0 && cp != NULL)
                printf("- %s stopped doing work at the same time. %s (pid %ld) was taking the CPU, but\n"
                       "  Kickgate could not lower its priority; it went on to restart the services.\n", who, nm, jnum(cp, "pid", 0));
            else
                printf("- %s stopped doing work at the same time. Nothing above them was using the CPU,\n"
                       "  so Kickgate went on to restart them.\n", who);
            restarts_in_episode = 0;
            told++;
        } else if (strcmp(ev, "simultaneous-stall-cleared") == 0) {
            jlist(l, "services", who, sizeof who);
            printf("- %s are doing work again%s.\n", who,
                   restarts_in_episode ? "" : "; nothing was restarted and the machine was not reset");
            told++;
        } else if (strcmp(ev, "restart-service") == 0) {
            printf("- %s had stopped doing work; Kickgate restarted it (attempt %ld).\n", svc, jnum(l, "attempt", 1));
            restarts_in_episode++;
            told++;
        } else if (strcmp(ev, "restart-group") == 0) {
            jstr(l, "group", grp, sizeof grp);
            printf("- %s was still not doing work; Kickgate restarted its whole group (%s).\n", svc, grp);
            restarts_in_episode++;
            told++;
        } else if (strcmp(ev, "recovered") == 0) {
            printf("- %s is doing work again.\n", svc);
            told++;
        } else if (strcmp(ev, "stop-kicking") == 0) {
            jlist(l, "stalled", who, sizeof who);
            printf("- %s still did no work after the restarts. Kickgate saved the reason and stopped\n"
                   "  kicking the hardware watchdog, so the watchdog resets the machine.\n", who[0] ? who : svc);
            told++;
        } else if (strcmp(ev, "watchdog-driver-unreachable") == 0) {
            printf("- The watchdog driver stopped answering; Kickgate keeps trying to reach it.\n");
            told++;
        } else if (strcmp(ev, "watchdog-driver-reconnected") == 0) {
            printf("- The watchdog driver is answering again; kicks resumed.\n");
            told++;
        } else if (strcmp(ev, "register-refused") == 0) {
            printf("- Refused a registration as \"%s\" from pid %ld: that name is not in the configuration.\n", svc, jnum(l, "pid", 0));
            told++;
        } else if (strcmp(ev, "daemon-restart") == 0) {
            printf("- kickgated itself was restarted; supervision continued.\n");
            told++;
        } else if (strcmp(ev, "stable") == 0) {
            printf("- Ran healthy long enough after the watchdog resets: the reset loop is over.\n");
            told++;
        }
    }
    if (told <= 1) printf("- Nothing else happened: no service has stopped doing work.\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) goto usage;
    const char *cmd = argv[1];
    if (strcmp(cmd, "status") == 0) {
        char buf[4096];
        if (read_status(buf, sizeof buf) != 0) { perror("kgctl: " KG_PATH); return 1; }
        fputs(buf, stdout);
        return 0;
    }
    if (strcmp(cmd, "why") == 0) return why();
    if (strcmp(cmd, "history") == 0) {
        char path[200];
        snprintf(path, sizeof path, "%s/history.jsonl", dir);
        if (argc < 3) return cat(path);
        int want = atoi(argv[2]);
        FILE *f = fopen(path, "r");
        if (!f) { perror(path); return 1; }
        char *lines[256] = { 0 };
        char line[1024];
        int n = 0;
        while (fgets(line, sizeof line, f)) { free(lines[n % 256]); lines[n % 256] = strdup(line); n++; }
        fclose(f);
        for (int i = n > want ? n - want : 0; i < n; i++) fputs(lines[i % 256], stdout);
        return 0;
    }
    if (strcmp(cmd, "cause") == 0) {
        char path[200];
        snprintf(path, sizeof path, "%s/cause.json", dir);
        if (access(path, R_OK) == 0) return cat(path);           /* decided this boot */
        snprintf(path, sizeof path, "%s/last-cause.json", dir);  /* why the previous boot ended */
        return cat(path);
    }
    if (strcmp(cmd, "inject") == 0 && argc >= 4) {
        int pid = pid_of(argv[2]);
        if (pid <= 0) { fprintf(stderr, "kgctl: service %s not connected\n", argv[2]); return 1; }
        int sig = strcmp(argv[3], "livelock") == 0 ? SIGUSR1 : strcmp(argv[3], "wedge") == 0 ? SIGUSR2
                : strcmp(argv[3], "crash") == 0 ? SIGSEGV : 0;
        if (sig == 0) goto usage;
        if (kill(pid, sig) != 0) { perror("kgctl: kill"); return 1; }
        printf("{\"injected\":\"%s\",\"service\":\"%s\",\"pid\":%d}\n", argv[3], argv[2], pid);
        return 0;
    }
    if (strcmp(cmd, "crashloop") == 0 && argc >= 4) {
        char path[200];
        snprintf(path, sizeof path, "%s/crashloop-%s", dir, argv[2]);
        FILE *f = fopen(path, "w");
        if (!f) { perror(path); return 1; }
        fprintf(f, "%d\n", atoi(argv[3]));
        fflush(f);
        fsync(fileno(f));
        fclose(f);
        return 0;
    }
    if (strcmp(cmd, "fault") == 0 && argc >= 5) {
        char path[200];
        if (strcmp(argv[4], "sticky") == 0) snprintf(path, sizeof path, "/dev/shmem/kg-fault-%s", argv[2]);
        else snprintf(path, sizeof path, "%s/fault-%s", dir, argv[2]);
        FILE *f = fopen(path, "w");
        if (!f) { perror(path); return 1; }
        fprintf(f, "%s\n", argv[3]);
        fflush(f);
        fsync(fileno(f));
        fclose(f);
        if (strcmp(argv[4], "persistent") == 0) sync();
        int pid = pid_of(argv[2]);
        if (pid > 0) kill(pid, strcmp(argv[3], "wedge") == 0 ? SIGUSR2 : SIGUSR1);
        printf("{\"fault\":\"%s\",\"service\":\"%s\",\"scope\":\"%s\",\"pid\":%d}\n", argv[3], argv[2], argv[4], pid);
        return 0;
    }
    if (strcmp(cmd, "clear") == 0 && argc >= 3) {
        char path[200];
        snprintf(path, sizeof path, "/dev/shmem/kg-fault-%s", argv[2]);
        unlink(path);
        snprintf(path, sizeof path, "%s/fault-%s", dir, argv[2]);
        unlink(path);
        snprintf(path, sizeof path, "%s/crashloop-%s", dir, argv[2]);
        unlink(path);
        sync();
        return 0;
    }
    if (strcmp(cmd, "work") == 0) {
        static const char *def[] = { "sampler", "uplink", "writer" };
        int n = argc > 2 ? argc - 2 : 3;
        printf("{");
        for (int i = 0; i < n; i++) {
            const char *svc = argc > 2 ? argv[i + 2] : def[i];
            char path[64];
            snprintf(path, sizeof path, "/kg-work-%s", svc);
            long long v = -1;
            int fd = shm_open(path, O_RDONLY, 0);
            if (fd >= 0) {
                void *p = mmap(NULL, sizeof(uint64_t), PROT_READ, MAP_SHARED, fd, 0);
                if (p != MAP_FAILED) { v = (long long)*(volatile uint64_t *)p; munmap(p, sizeof(uint64_t)); }
                close(fd);
            }
            printf("%s\"%s\":%lld", i ? "," : "", svc, v);
        }
        printf("}\n");
        return 0;
    }
    if (strcmp(cmd, "hog") == 0 && argc >= 4) {
        struct sched_param sp = { .sched_priority = atoi(argv[2]) };
        pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
        struct timespec t0, t;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        double secs = atof(argv[3]);
        do { clock_gettime(CLOCK_MONOTONIC, &t); }
        while ((double)(t.tv_sec - t0.tv_sec) + (double)(t.tv_nsec - t0.tv_nsec) / 1e9 < secs);
        return 0;
    }
usage:
    fprintf(stderr, "usage: kgctl why | status | history [n] | cause | inject <svc> livelock|wedge|crash |\n"
                    "             crashloop <svc> <n> | fault <svc> livelock|wedge sticky|persistent |\n"
                    "             clear <svc> | hog <prio> <seconds>\n");
    return 2;
}
