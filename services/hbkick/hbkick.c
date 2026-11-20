/*
 * hbkick — baseline: a conventional watchdog kicker. Arms /dev/watchdog0 and kicks it
 * on a fixed period for as long as the process runs. This is the common "watchdog
 * daemon" pattern that Kickgate is compared against: it proves the kicker is alive,
 * not that the system is doing its job.
 *
 *   hbkick [-w /dev/watchdog0] [-t timeout_ms] [-P period_ms] [-p prio]
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "qwdt/qwdt.h"

int main(int argc, char **argv)
{
    const char *path = "/dev/watchdog0";
    uint32_t timeout = 6000, period = 500;
    int prio = 10, opt;
    while ((opt = getopt(argc, argv, "w:t:P:p:")) != -1) {
        switch (opt) {
        case 'w': path = optarg; break;
        case 't': timeout = (uint32_t)strtoul(optarg, NULL, 0); break;
        case 'P': period = (uint32_t)strtoul(optarg, NULL, 0); break;
        case 'p': prio = atoi(optarg); break;
        default: return 2;
        }
    }
    struct sched_param sp = { .sched_priority = prio };
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
    int fd = -1;
    for (;;) {
        if (fd < 0) {
            fd = qwdt_open(path);
            if (fd >= 0) {
                struct qwdt_info in;
                if (qwdt_info(fd, &in) == 0 && !in.status.armed) qwdt_arm(fd, timeout);
            }
        }
        if (fd >= 0 && qwdt_kick(fd) != 0) { close(fd); fd = -1; }
        usleep(period * 1000u);
    }
}
