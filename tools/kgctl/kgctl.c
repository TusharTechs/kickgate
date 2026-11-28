/*
 * kgctl — operator and test tool for Kickgate.
 *
 *   kgctl status                         current supervision state (JSON)
 *   kgctl history [n]                    last n events from the durable history
 *   kgctl metrics                        Prometheus text exposition (as kgwebd serves it)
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
#include "kgate/kgreport.h"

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


static int alive(long pid) { return pid > 0 && (kill((pid_t)pid, 0) == 0 || errno == EPERM); }

/* kgctl why: plain-English account (lib/kgate/src/kgreport.c) */
static int why(void)
{
    char st[4096], path[200];
    int have = read_status(st, sizeof st) == 0;
    snprintf(path, sizeof path, "%s/history.jsonl", dir);
    char **lines;
    int n = kgr_load_lines(path, &lines, 512, NULL);
    kgr_why(stdout, have ? st : NULL, lines, n, alive);
    kgr_free_lines(lines, n);
    return 0;
}

/* kgctl metrics: Prometheus text, as kgwebd serves it */
static int metrics(void)
{
    char st[4096], path[200], host[64] = "";
    int have = read_status(st, sizeof st) == 0;
    snprintf(path, sizeof path, "%s/history.jsonl", dir);
    gethostname(host, sizeof host - 1);
    char **lines;
    int n = kgr_load_lines(path, &lines, 4096, NULL);
    kgr_metrics(stdout, host, have ? st : NULL, lines, n);
    kgr_free_lines(lines, n);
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
    if (strcmp(cmd, "metrics") == 0) return metrics();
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
    fprintf(stderr, "usage: kgctl why | metrics | status | history [n] | cause | inject <svc> livelock|wedge|crash |\n"
                    "             crashloop <svc> <n> | fault <svc> livelock|wedge sticky|persistent |\n"
                    "             clear <svc> | hog <prio> <seconds>\n");
    return 2;
}
