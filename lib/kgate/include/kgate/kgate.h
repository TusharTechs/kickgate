/*
 * kgate — client library for services supervised by kickgated.
 *
 * A service proves it is doing useful work, not merely that it is alive:
 *
 *     int kg = kg_register("uplink", 2000, KG_CRITICAL);   // window 2 s
 *     for (;;) { do_work(); kg_progress(kg, ++frames_sent); }
 *
 * kg_heartbeat() exists for comparison with liveness-only supervision; kickgated
 * ignores heartbeats unless it runs in heartbeat mode.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef KGATE_KGATE_H
#define KGATE_KGATE_H

#include <stdint.h>
#include <devctl.h>

#define KG_PATH        "/dev/kickgate"
#define KG_NAME_MAX    32
#define KG_CRITICAL    0x1u

struct kg_register_msg {
    char     name[KG_NAME_MAX];
    uint32_t window_ms;      /* progress must advance at least once per window */
    uint32_t flags;          /* KG_CRITICAL */
};

struct kg_progress_msg {
    uint64_t work;           /* monotonically increasing work counter */
};

#define KG_DCMD_BASE   0x5800
#define DCMD_KG_REGISTER   __DIOT(_DCMD_MISC, KG_DCMD_BASE + 0, struct kg_register_msg)
#define DCMD_KG_PROGRESS   __DIOT(_DCMD_MISC, KG_DCMD_BASE + 1, struct kg_progress_msg)
#define DCMD_KG_HEARTBEAT  __DION(_DCMD_MISC, KG_DCMD_BASE + 2)

int kg_register(const char *name, uint32_t window_ms, uint32_t flags);  /* returns handle (fd) */
int kg_progress(int kg, uint64_t work);
int kg_heartbeat(int kg);
int kg_close(int kg);

#endif
