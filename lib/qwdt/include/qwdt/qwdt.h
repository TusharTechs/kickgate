/*
 * qwdt — hardware watchdog interface for QNX OS 8.0.
 *
 * Two layers:
 *   1. A backend interface (struct qwdt_backend) that a watchdog daemon uses to drive
 *      one piece of watchdog hardware (or a software stand-in).
 *   2. The devctl protocol served on /dev/watchdog<N> by qwdtd, so any QNX program can
 *      use a hardware watchdog through an ordinary file descriptor.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef QWDT_QWDT_H
#define QWDT_QWDT_H

#include <stdint.h>
#include <devctl.h>

#define QWDT_API_VERSION 1

/* ---------------------------------------------------------------- backends */

struct qwdt_status {
    uint32_t armed;          /* hardware timer is counting */
    uint32_t timeout_ms;     /* configured expiry (both stages), 0 if unknown */
    uint32_t prev_reset;     /* hardware reports that the previous reset was a watchdog reset */
    uint32_t flags;          /* QWDT_F_* */
};

#define QWDT_F_HARDWARE   0x0001u  /* backed by real (or emulated) watchdog hardware */
#define QWDT_F_ADOPTED    0x0002u  /* daemon found the timer already running and adopted it */

struct qwdt_backend {
    const char *name;
    uint32_t min_timeout_ms, max_timeout_ms;
    int  (*open)(void **ctx);                              /* find + map the device */
    int  (*is_running)(void *ctx, int *running);           /* timer already counting? */
    int  (*arm)(void *ctx, uint32_t timeout_ms);           /* program timeout, start */
    int  (*kick)(void *ctx);                               /* restart the countdown */
    int  (*disarm)(void *ctx);
    int  (*prev_reset)(void *ctx, int *was_watchdog);
    int  (*clear_prev_reset)(void *ctx);
    void (*close)(void *ctx);
};

extern const struct qwdt_backend qwdt_backend_i6300esb;
extern const struct qwdt_backend qwdt_backend_soft;
const struct qwdt_backend *qwdt_backend_find(const char *name);

/* ------------------------------------------------- /dev/watchdog devctl API */

#define QWDT_DCMD_BASE  0x5700

struct qwdt_info {
    char     backend[32];
    uint32_t api_version;
    uint32_t min_timeout_ms, max_timeout_ms;
    struct qwdt_status status;
    uint64_t kicks;          /* kicks served since the daemon started */
};

#define DCMD_QWDT_GETINFO      __DIOF(_DCMD_MISC, QWDT_DCMD_BASE + 0, struct qwdt_info)
#define DCMD_QWDT_ARM          __DIOT(_DCMD_MISC, QWDT_DCMD_BASE + 1, uint32_t)   /* timeout ms */
#define DCMD_QWDT_KICK         __DION(_DCMD_MISC, QWDT_DCMD_BASE + 2)
#define DCMD_QWDT_DISARM       __DION(_DCMD_MISC, QWDT_DCMD_BASE + 3)
#define DCMD_QWDT_CLEAR_PREV   __DION(_DCMD_MISC, QWDT_DCMD_BASE + 4)

/* client helpers (lib/qwdt/src/qwdt_client.c) */
int qwdt_open(const char *path);                      /* returns fd or -1 */
int qwdt_info(int fd, struct qwdt_info *info);
int qwdt_arm(int fd, uint32_t timeout_ms);
int qwdt_kick(int fd);
int qwdt_disarm(int fd);
int qwdt_clear_prev(int fd);

#endif
