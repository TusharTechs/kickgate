/*
 * logpack — a stand-in for a misbehaving batch job (a log compressor someone deployed at
 * too high a priority). It burns CPU on N threads at a SCHED_FIFO priority; with -r it
 * puts its threads back to that priority every second, as a job that "fixes" its own
 * priority would. Used to test Kickgate's culprit scan; it does nothing useful.
 *
 * With -d, it is busy only that percentage of each 100 ms and sleeps the rest: legitimate
 * high-priority work that leaves the services enough CPU (a control case).
 *
 *   logpack [-p priority] [-t threads] [-s seconds] [-r] [-d duty_percent]
 * SPDX-License-Identifier: Apache-2.0
 */
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static int prio = 20, reassert, duty = 100;
static double secs = 30;

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static void *burn(void *arg)
{
    (void)arg;
    struct sched_param sp = { .sched_priority = prio };
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
    double t0 = now(), last = t0;
    volatile unsigned long x = 0;
    while (now() - t0 < secs) {
        if (duty < 100) {                                 /* busy duty% of each 100 ms */
            double p0 = now();
            while (now() - p0 < duty / 1000.0) for (int i = 0; i < 10000; i++) x += (unsigned long)i * 2654435761u;
            struct timespec rest = { 0, (long)((100 - duty) * 1000000L) };
            nanosleep(&rest, NULL);
            continue;
        }
        for (int i = 0; i < 100000; i++) x += (unsigned long)i * 2654435761u;
        if (reassert && now() - last >= 1.0) {           /* undo anyone's demotion */
            pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
            last = now();
        }
    }
    return NULL;
}

int main(int argc, char **argv)
{
    int threads = 1, c;
    while ((c = getopt(argc, argv, "p:t:s:rd:")) != -1) {
        switch (c) {
        case 'p': prio = atoi(optarg); break;
        case 't': threads = atoi(optarg); break;
        case 's': secs = atof(optarg); break;
        case 'r': reassert = 1; break;
        case 'd': duty = atoi(optarg); if (duty < 1) duty = 1; if (duty > 100) duty = 100; break;
        default: fprintf(stderr, "usage: logpack [-p prio] [-t threads] [-s seconds] [-r] [-d duty_percent]\n"); return 2;
        }
    }
    if (threads < 1) threads = 1;
    if (threads > 16) threads = 16;
    pthread_t t[16];
    for (int i = 1; i < threads; i++) pthread_create(&t[i], NULL, burn, NULL);
    burn(NULL);
    for (int i = 1; i < threads; i++) pthread_join(t[i], NULL);
    return 0;
}
