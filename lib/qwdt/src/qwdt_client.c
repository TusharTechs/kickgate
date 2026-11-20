/*
 * qwdt: /dev/watchdog client helpers (no hardware dependencies).
 * SPDX-License-Identifier: Apache-2.0
 */
#include <devctl.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include "qwdt/qwdt.h"

static int dc(int fd, int cmd, void *data, size_t n)
{
    int e = devctl(fd, cmd, data, n, NULL);
    if (e != EOK) { errno = e; return -1; }
    return 0;
}

int qwdt_open(const char *path) { return open(path != NULL ? path : "/dev/watchdog0", O_RDWR); }
int qwdt_info(int fd, struct qwdt_info *info) { return dc(fd, DCMD_QWDT_GETINFO, info, sizeof *info); }
int qwdt_arm(int fd, uint32_t timeout_ms) { return dc(fd, DCMD_QWDT_ARM, &timeout_ms, sizeof timeout_ms); }
int qwdt_kick(int fd) { return dc(fd, DCMD_QWDT_KICK, NULL, 0); }
int qwdt_disarm(int fd) { return dc(fd, DCMD_QWDT_DISARM, NULL, 0); }
int qwdt_clear_prev(int fd) { return dc(fd, DCMD_QWDT_CLEAR_PREV, NULL, 0); }
