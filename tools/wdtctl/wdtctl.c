/*
 * wdtctl — command-line client for /dev/watchdog<N> (qwdtd).
 *   wdtctl [-n path] info | arm <ms> | kick [count interval_ms] | disarm | clear-prev
 * SPDX-License-Identifier: Apache-2.0
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "qwdt/qwdt.h"

static int usage(void)
{
    fprintf(stderr, "usage: wdtctl [-n path] info | arm <ms> | kick [count interval_ms] | disarm | clear-prev\n");
    return 2;
}

int main(int argc, char **argv)
{
    const char *path = "/dev/watchdog0";
    int a = 1;
    if (argc > 2 && strcmp(argv[1], "-n") == 0) { path = argv[2]; a = 3; }
    if (a >= argc) return usage();
    int fd = qwdt_open(path);
    if (fd < 0) { fprintf(stderr, "wdtctl: %s: %s\n", path, strerror(errno)); return 1; }
    const char *cmd = argv[a];
    int rc = 0;
    if (strcmp(cmd, "info") == 0) {
        struct qwdt_info i;
        rc = qwdt_info(fd, &i);
        if (rc == 0) {
            printf("{\"backend\":\"%s\",\"api\":%u,\"armed\":%u,\"timeout_ms\":%u,\"prev_reset\":%u,\"hardware\":%d,\"adopted\":%d,\"kicks\":%llu}\n",
                   i.backend, i.api_version, i.status.armed, i.status.timeout_ms, i.status.prev_reset,
                   (i.status.flags & QWDT_F_HARDWARE) != 0, (i.status.flags & QWDT_F_ADOPTED) != 0,
                   (unsigned long long)i.kicks);
        }
    } else if (strcmp(cmd, "arm") == 0 && a + 1 < argc) {
        rc = qwdt_arm(fd, (uint32_t)strtoul(argv[a + 1], NULL, 0));
    } else if (strcmp(cmd, "kick") == 0) {
        unsigned n = a + 1 < argc ? (unsigned)strtoul(argv[a + 1], NULL, 0) : 1;
        unsigned iv = a + 2 < argc ? (unsigned)strtoul(argv[a + 2], NULL, 0) : 0;
        for (unsigned k = 0; k < n && rc == 0; k++) { rc = qwdt_kick(fd); if (iv) usleep(iv * 1000u); }
    } else if (strcmp(cmd, "disarm") == 0) {
        rc = qwdt_disarm(fd);
    } else if (strcmp(cmd, "clear-prev") == 0) {
        rc = qwdt_clear_prev(fd);
    } else {
        return usage();
    }
    if (rc != 0) { fprintf(stderr, "wdtctl: %s: %s\n", cmd, strerror(errno)); return 1; }
    return 0;
}
