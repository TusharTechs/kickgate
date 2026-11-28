/*
 * confq — a stand-in client that polls confd (/dev/confd) in a tight loop at a given
 * priority, for a given time. With confd it reproduces a CPU hog that is a server
 * working for a high-priority client. Used to test Kickgate's culprit scan.
 *
 *   confq [-p priority] [-s seconds]
 * SPDX-License-Identifier: Apache-2.0
 */
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int prio = 20, c;
    double secs = 30;
    while ((c = getopt(argc, argv, "p:s:")) != -1) {
        if (c == 'p') prio = atoi(optarg);
        else if (c == 's') secs = atof(optarg);
    }
    struct sched_param sp = { .sched_priority = prio };
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
    struct timespec t0, t;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    char buf[32];
    do {
        int fd = open("/dev/confd", O_RDONLY);
        if (fd < 0) { perror("confq: /dev/confd"); return 1; }
        if (read(fd, buf, sizeof buf) < 0) { perror("confq: read"); close(fd); return 1; }
        close(fd);
        clock_gettime(CLOCK_MONOTONIC, &t);
    } while ((double)(t.tv_sec - t0.tv_sec) + (double)(t.tv_nsec - t0.tv_nsec) / 1e9 < secs);
    return 0;
}
