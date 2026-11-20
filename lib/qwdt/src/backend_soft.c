/*
 * qwdt backend: software watchdog. No hardware: a thread in the daemon reboots the
 * system with sysmgr_reboot() when the countdown expires. Weaker than hardware (it
 * dies with the daemon) and provided so Kickgate runs on targets without a supported
 * watchdog device.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/sysmgr.h>
#include <time.h>
#include <unistd.h>

#include "qwdt/qwdt.h"

struct soft {
    pthread_t thr;
    _Atomic uint64_t deadline_ms;   /* 0 = disarmed */
    _Atomic uint32_t timeout_ms;
    int started;
};

static uint64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static void *watch(void *arg)
{
    struct soft *s = arg;
    for (;;) {
        usleep(50000);
        uint64_t d = atomic_load(&s->deadline_ms);
        if (d != 0 && now_ms() >= d) {
            fprintf(stderr, "qwdt-soft: countdown expired, rebooting\n");
            sysmgr_reboot();
            atomic_store(&s->deadline_ms, 0);
        }
    }
    return NULL;
}

static int soft_open(void **ctx)
{
    struct soft *s = calloc(1, sizeof *s);
    if (s == NULL) return -1;
    if (pthread_create(&s->thr, NULL, watch, s) != 0) { free(s); return -1; }
    s->started = 1;
    *ctx = s;
    return 0;
}

static int soft_is_running(void *ctx, int *running) { (void)ctx; *running = 0; return 0; }

static int soft_arm(void *ctx, uint32_t timeout_ms)
{
    struct soft *s = ctx;
    atomic_store(&s->timeout_ms, timeout_ms);
    atomic_store(&s->deadline_ms, now_ms() + timeout_ms);
    return 0;
}

static int soft_kick(void *ctx)
{
    struct soft *s = ctx;
    if (atomic_load(&s->deadline_ms) != 0) atomic_store(&s->deadline_ms, now_ms() + atomic_load(&s->timeout_ms));
    return 0;
}

static int soft_disarm(void *ctx) { struct soft *s = ctx; atomic_store(&s->deadline_ms, 0); return 0; }
static int soft_prev_reset(void *ctx, int *was) { (void)ctx; *was = 0; return 0; }
static int soft_clear_prev(void *ctx) { (void)ctx; return 0; }
static void soft_close(void *ctx) { (void)ctx; }

const struct qwdt_backend qwdt_backend_soft = {
    .name = "soft",
    .min_timeout_ms = 100,
    .max_timeout_ms = 3600000,
    .open = soft_open,
    .is_running = soft_is_running,
    .arm = soft_arm,
    .kick = soft_kick,
    .disarm = soft_disarm,
    .prev_reset = soft_prev_reset,
    .clear_prev_reset = soft_clear_prev,
    .close = soft_close,
};
