/*
 * Kickgate decision core: OS-independent, unit-tested on the host.
 *
 * Every period the daemon calls kg_evaluate() with the current time; it returns
 * whether to kick the hardware watchdog and which escalation actions to take.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef KICKGATE_LADDER_H
#define KICKGATE_LADDER_H

#include <stddef.h>
#include <stdint.h>

#define KG_MAX_SVCS   16
#define KG_STR        32

typedef enum { KG_MODE_PROGRESS = 0, KG_MODE_HEARTBEAT = 1 } kg_mode_t;

typedef enum {
    KG_RUNG_HEALTHY = 0,
    KG_RUNG_SVC_RESTART = 1,     /* restarted the service */
    KG_RUNG_GROUP_RESTART = 2,   /* restarted the service's group */
    KG_RUNG_RESET = 3,           /* stopped kicking: hardware reset expected */
} kg_rung_t;

typedef struct {
    char      name[KG_STR];
    char      component[KG_STR];   /* slm component to restart (defaults to name) */
    char      group[KG_STR];       /* group of components restarted together */
    uint32_t  window_ms;
    int       critical;
    /* runtime */
    int       connected;           /* a live client is registered under this name */
    int       pid;
    uint64_t  last_progress_ms;    /* last work advance, or (re)registration: start of the window */
    uint64_t  last_work_ms;        /* last time the work counter really advanced */
    uint64_t  last_heartbeat_ms;
    uint64_t  work;
    kg_rung_t rung;
    uint64_t  rung_since_ms;
    uint32_t  svc_restarts;        /* restarts at rung 1 in the current incident */
    uint32_t  incidents;
    uint32_t  backoff_ms;          /* degraded mode: delay before the next restart */
} kg_svc_t;

typedef struct {
    kg_mode_t mode;
    uint32_t  grace_ms;            /* after an action, wait this long before judging again */
    uint32_t  svc_restarts_max;    /* rung-1 restarts before escalating to the group */
    int       degraded;            /* boot-loop limit reached: never stop kicking; restart only
                                      the failing service, with exponential backoff */
    uint32_t  backoff_max_ms;      /* cap for degraded-mode backoff (default 60000) */
} kg_policy_t;

typedef enum {
    KG_ACT_RESTART_SVC = 1,
    KG_ACT_RESTART_GROUP = 2,
    KG_ACT_STOP_KICKING = 3,
    KG_ACT_RECOVERED = 4,          /* a service in an incident made progress again */
} kg_act_kind_t;

typedef struct {
    kg_act_kind_t kind;
    int           svc;             /* index into the service table */
    kg_rung_t     rung;            /* rung reached by this action */
    uint64_t      stalled_ms;      /* how long the service had made no progress */
} kg_action_t;

typedef struct {
    kg_policy_t policy;
    kg_svc_t    svc[KG_MAX_SVCS];
    int         nsvc;
    uint64_t    start_ms;
    int         stop_kicking;      /* latched once rung 3 is reached */
} kg_state_t;

void kg_init(kg_state_t *st, const kg_policy_t *policy, uint64_t now_ms);
int  kg_add_service(kg_state_t *st, const char *name, uint32_t window_ms, int critical,
                    const char *component, const char *group);
int  kg_find(const kg_state_t *st, const char *name);

/* client events */
int  kg_on_register(kg_state_t *st, const char *name, uint32_t window_ms, int critical, int pid, uint64_t now_ms);
void kg_on_progress(kg_state_t *st, int svc, uint64_t work, uint64_t now_ms);
void kg_on_heartbeat(kg_state_t *st, int svc, uint64_t now_ms);
void kg_on_disconnect(kg_state_t *st, int svc, uint64_t now_ms);

/* returns 1 to kick, 0 not to; fills up to max actions in out[], count in *nact */
int  kg_evaluate(kg_state_t *st, uint64_t now_ms, kg_action_t *out, int max, int *nact);

const char *kg_rung_name(kg_rung_t r);
const char *kg_act_name(kg_act_kind_t k);

#endif
