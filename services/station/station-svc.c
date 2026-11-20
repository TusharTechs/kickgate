/*
 * station-svc — a demo station service supervised by kickgated.
 *
 * A work thread does one unit of work per interval (sample, upload, write) and reports
 * the work counter with kg_progress(); a separate heartbeat thread calls kg_heartbeat()
 * the way a liveness-only watchdog client would. Faults are injected with signals:
 *
 *   SIGUSR1  livelock: the work thread spins without completing work; heartbeats continue
 *   SIGUSR2  wedge: the work thread blocks forever; heartbeats continue
 *   SIGSEGV  crash (default action)
 *   crash loop: if <state-dir>/crashloop-<name> holds N > 0, decrement it and crash at start
 *   sticky fault:     /dev/shmem/kg-fault-<name>  ("livelock"|"wedge") applies at every start
 *                     until the machine reboots (RAM-backed), e.g. a wedged peripheral
 *   persistent fault: <state-dir>/fault-<name> applies at every start, across reboots,
 *                     e.g. a bad configuration pushed to the station
 *
 *   station-svc -n <name> [-w window_ms] [-i interval_ms] [-p prio] [-c] [-d state-dir]
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "kgate/kgate.h"

static atomic_int fault;
/* Work counter published in shared memory (/dev/shmem/kg-work-<name>) so an observer
 * independent of kickgated can tell whether the station is doing its job. */
static volatile uint64_t *pub;

static void publish_init(const char *name)
{
    char path[64];
    snprintf(path, sizeof path, "/kg-work-%s", name);
    int fd = shm_open(path, O_RDWR | O_CREAT, 0644);
    if (fd < 0) return;
    if (ftruncate(fd, sizeof(uint64_t)) == 0) {
        void *p = mmap(NULL, sizeof(uint64_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (p != MAP_FAILED) pub = p;
    }
    close(fd);
}          /* 0 none, 1 livelock, 2 wedge */
static int kg = -1;
static uint32_t interval_ms = 200;

static void on_signal(int sig)
{
    if (sig == SIGUSR1) atomic_store(&fault, 1);
    if (sig == SIGUSR2) atomic_store(&fault, 2);
}

static void *heartbeat(void *arg)
{
    (void)arg;
    for (;;) { kg_heartbeat(kg); usleep(200000); }
    return NULL;
}

static int fault_from(const char *path)
{
    FILE *f = fopen(path, "r");
    if (f == NULL) return 0;
    char word[32] = "";
    int r = fscanf(f, "%31s", word);
    fclose(f);
    if (r != 1) return 0;
    if (strcmp(word, "livelock") == 0) return 1;
    if (strcmp(word, "wedge") == 0) return 2;
    return 0;
}

static void crash_loop_check(const char *dir, const char *name)
{
    char path[200];
    snprintf(path, sizeof path, "%s/crashloop-%s", dir, name);
    FILE *f = fopen(path, "r+");
    if (f == NULL) return;
    int n = 0;
    if (fscanf(f, "%d", &n) == 1 && n > 0) {
        rewind(f);
        fprintf(f, "%d\n", n - 1);
        fflush(f);
        fsync(fileno(f));
        fclose(f);
        fprintf(stderr, "station-svc %s: crash loop (%d left)\n", name, n - 1);
        abort();
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    const char *name = NULL, *dir = "/data/kickgate";
    uint32_t window = 2000;
    int prio = 10, critical = 0, opt;
    while ((opt = getopt(argc, argv, "n:w:i:p:cd:")) != -1) {
        switch (opt) {
        case 'n': name = optarg; break;
        case 'w': window = (uint32_t)strtoul(optarg, NULL, 0); break;
        case 'i': interval_ms = (uint32_t)strtoul(optarg, NULL, 0); break;
        case 'p': prio = atoi(optarg); break;
        case 'c': critical = 1; break;
        case 'd': dir = optarg; break;
        default: break;
        }
    }
    if (name == NULL) { fprintf(stderr, "usage: station-svc -n name [-w ms] [-i ms] [-p prio] [-c] [-d dir]\n"); return 2; }
    struct sched_param sp = { .sched_priority = prio };
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
    signal(SIGUSR1, on_signal);
    signal(SIGUSR2, on_signal);

    crash_loop_check(dir, name);
    char fpath[200];
    snprintf(fpath, sizeof fpath, "/dev/shmem/kg-fault-%s", name);
    int f0 = fault_from(fpath);
    snprintf(fpath, sizeof fpath, "%s/fault-%s", dir, name);
    if (f0 == 0) f0 = fault_from(fpath);
    if (f0 != 0) {
        fprintf(stderr, "station-svc %s: starting with injected fault %d\n", name, f0);
        atomic_store(&fault, f0);
    }
    publish_init(name);
    kg = kg_register(name, window, critical ? KG_CRITICAL : 0);
    pthread_t hb;
    pthread_create(&hb, NULL, heartbeat, NULL);

    uint64_t work = 0;
    sem_t never;
    sem_init(&never, 0, 0);
    for (;;) {
        int f = atomic_load(&fault);
        if (f == 1) {                       /* livelock: busy, no completed work */
            for (volatile uint32_t spin = 0; spin < 2000000u; spin++) { }
            usleep(1000);
            continue;
        }
        if (f == 2) sem_wait(&never);       /* wedge: blocked forever */
        usleep(interval_ms * 1000u);        /* one unit of work */
        work++;
        if (pub) (*pub)++;          /* total work across restarts of this service */
        kg_progress(kg, work);
    }
}
