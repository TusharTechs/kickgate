/*
 * wdt-exercise — drives a qwdt backend through an oracle scenario on the QNX target.
 * The oracle judges the driver only from QEMU's trace and events; this program just
 * exercises it and prints guest-time markers to the serial console.
 *
 *   wdt-exercise kickstop <timeout_ms> <kicks> <kick_ms>   arm, kick, stop, tick until expiry
 *   wdt-exercise adopt1 <timeout_ms> <kicks> <kick_ms>     arm, kick, exit with the timer running
 *   wdt-exercise adopt2 <kicks> <kick_ms>                  restart path: adopt if running, kick, stop
 *
 * Linked against the backend under test (lib/qwdt/src/backend_i6300esb.c or a mutant).
 * SPDX-License-Identifier: Apache-2.0
 */
#include <fcntl.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "qwdt/qwdt.h"

static int tty = -1;

static uint64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static void say(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n > 0) {
        if (write(1, buf, (size_t)n) < 0) { /* best effort */ }
        if (tty >= 0 && write(tty, buf, (size_t)n) < 0) { /* best effort */ }
    }
}

static void kick_loop(const struct qwdt_backend *be, void *ctx, unsigned kicks, unsigned kick_ms)
{
    for (unsigned i = 1; i <= kicks; i++) {
        usleep(kick_ms * 1000u);
        be->kick(ctx);
        say("wdt-exercise: kick %u\n", i);
    }
}

static void tick_until_expiry(void)
{
    uint64_t t0 = now_ms();
    say("wdt-exercise: stopped\n");
    for (unsigned i = 0; i < 100000u; i++) {
        usleep(100000);
        say("wdt-exercise: tick +%" PRIu64 "\n", now_ms() - t0);
    }
}

int main(int argc, char **argv)
{
    tty = open("/dev/ser1", O_WRONLY);
    const struct qwdt_backend *be = &qwdt_backend_i6300esb;
    void *ctx = NULL;
    if (argc < 2 || be->open(&ctx) != 0) { say("wdt-exercise: backend open failed\n"); return 1; }
    const char *mode = argv[1];
    if (strcmp(mode, "kickstop") == 0 && argc >= 5) {
        uint32_t t = (uint32_t)strtoul(argv[2], NULL, 0);
        unsigned kicks = (unsigned)strtoul(argv[3], NULL, 0), kms = (unsigned)strtoul(argv[4], NULL, 0);
        be->arm(ctx, t);
        say("wdt-exercise: armed timeout=%u kicks=%u\n", t, kicks);
        kick_loop(be, ctx, kicks, kms);
        tick_until_expiry();
        return 0;
    }
    if (strcmp(mode, "adopt1") == 0 && argc >= 5) {
        uint32_t t = (uint32_t)strtoul(argv[2], NULL, 0);
        unsigned kicks = (unsigned)strtoul(argv[3], NULL, 0), kms = (unsigned)strtoul(argv[4], NULL, 0);
        be->arm(ctx, t);
        say("wdt-exercise: armed timeout=%u kicks=%u phase1_kicks=%u\n", t, kicks, kicks + 1);
        kick_loop(be, ctx, kicks, kms);
        say("wdt-exercise: phase1 exit\n");
        return 0;                     /* the process ends; the hardware timer keeps running */
    }
    if (strcmp(mode, "adopt2") == 0 && argc >= 4) {
        unsigned kicks = (unsigned)strtoul(argv[2], NULL, 0), kms = (unsigned)strtoul(argv[3], NULL, 0);
        int running = 0;
        be->is_running(ctx, &running);
        say("wdt-exercise: adopt running=%d\n", running);
        if (!running) be->arm(ctx, 4000);   /* what a restarted daemon does when it sees no timer */
        kick_loop(be, ctx, kicks, kms);
        tick_until_expiry();
        return 0;
    }
    say("wdt-exercise: bad arguments\n");
    return 2;
}
