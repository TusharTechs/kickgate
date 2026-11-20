/*
 * Kickgate decision core (see ladder.h). No OS calls.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ladder.h"

#include <string.h>

static void copy_str(char *dst, const char *src)
{
    size_t n = 0;
    if (src != NULL) {
        for (; n < KG_STR - 1 && src[n] != '\0'; n++) dst[n] = src[n];
    }
    dst[n] = '\0';
}

void kg_init(kg_state_t *st, const kg_policy_t *policy, uint64_t now_ms)
{
    memset(st, 0, sizeof *st);
    st->policy = *policy;
    if (st->policy.svc_restarts_max == 0) st->policy.svc_restarts_max = 1;
    if (st->policy.backoff_max_ms == 0) st->policy.backoff_max_ms = 60000;
    st->start_ms = now_ms;
}

int kg_find(const kg_state_t *st, const char *name)
{
    for (int i = 0; i < st->nsvc; i++) {
        if (strncmp(st->svc[i].name, name, KG_STR) == 0) return i;
    }
    return -1;
}

int kg_add_service(kg_state_t *st, const char *name, uint32_t window_ms, int critical,
                   const char *component, const char *group)
{
    int i = kg_find(st, name);
    if (i < 0) {
        if (st->nsvc >= KG_MAX_SVCS) return -1;
        i = st->nsvc++;
    }
    kg_svc_t *s = &st->svc[i];
    copy_str(s->name, name);
    copy_str(s->component, (component != NULL && component[0] != '\0') ? component : name);
    copy_str(s->group, (group != NULL && group[0] != '\0') ? group : s->component);
    s->window_ms = window_ms;
    s->critical = critical;
    s->last_progress_ms = s->last_heartbeat_ms = st->start_ms;
    s->rung = KG_RUNG_HEALTHY;
    return i;
}

int kg_on_register(kg_state_t *st, const char *name, uint32_t window_ms, int critical, int pid, uint64_t now_ms)
{
    int i = kg_find(st, name);
    if (i < 0) {
        /* Unknown service: supervise it with the window it asked for. */
        i = kg_add_service(st, name, window_ms, critical, NULL, NULL);
        if (i < 0) return -1;
    } else if (window_ms != 0 && st->svc[i].window_ms == 0) {
        st->svc[i].window_ms = window_ms;
    }
    kg_svc_t *s = &st->svc[i];
    s->connected = 1;
    s->pid = pid;
    /* registration counts as a fresh start, not as progress of the previous instance */
    s->last_progress_ms = s->last_heartbeat_ms = now_ms;
    return i;
}

void kg_on_progress(kg_state_t *st, int i, uint64_t work, uint64_t now_ms)
{
    if (i < 0 || i >= st->nsvc) return;
    kg_svc_t *s = &st->svc[i];
    if (work > s->work) {
        s->work = work;
        s->last_progress_ms = now_ms;
        s->last_work_ms = now_ms;
    }
}

void kg_on_heartbeat(kg_state_t *st, int i, uint64_t now_ms)
{
    if (i < 0 || i >= st->nsvc) return;
    st->svc[i].last_heartbeat_ms = now_ms;
}

/* evidence of the kind the policy trusts, observed strictly after time t */
static int evidence_after(const kg_state_t *st, const kg_svc_t *s, uint64_t t)
{
    return st->policy.mode == KG_MODE_HEARTBEAT ? s->last_heartbeat_ms > t : s->last_work_ms > t;
}

void kg_on_disconnect(kg_state_t *st, int i, uint64_t now_ms)
{
    (void)now_ms;
    if (i < 0 || i >= st->nsvc) return;
    st->svc[i].connected = 0;
    st->svc[i].pid = 0;
    st->svc[i].work = 0;
}

static uint64_t last_evidence(const kg_state_t *st, const kg_svc_t *s)
{
    return st->policy.mode == KG_MODE_HEARTBEAT ? s->last_heartbeat_ms : s->last_progress_ms;
}

static void push(kg_action_t *out, int max, int *n, kg_act_kind_t k, int svc, kg_rung_t r, uint64_t stalled)
{
    if (*n < max) {
        out[*n].kind = k;
        out[*n].svc = svc;
        out[*n].rung = r;
        out[*n].stalled_ms = stalled;
    }
    (*n)++;
}

int kg_evaluate(kg_state_t *st, uint64_t now_ms, kg_action_t *out, int max, int *nact)
{
    int n = 0;
    for (int i = 0; i < st->nsvc; i++) {
        kg_svc_t *s = &st->svc[i];
        if (!s->critical || s->window_ms == 0) continue;
        uint64_t last = last_evidence(st, s);
        uint64_t stalled = now_ms > last ? now_ms - last : 0;
        int healthy = s->connected && stalled <= s->window_ms;

        /* Leaving an incident needs real work after the last action: a restarted
         * instance that registers but never completes work is still stalled. */
        if (healthy && s->rung != KG_RUNG_HEALTHY && !evidence_after(st, s, s->rung_since_ms)) healthy = 0;

        if (healthy) {
            if (s->rung != KG_RUNG_HEALTHY && s->rung != KG_RUNG_RESET) {
                push(out, max, &n, KG_ACT_RECOVERED, i, s->rung, 0);
                s->rung = KG_RUNG_HEALTHY;
                s->svc_restarts = 0;
                s->backoff_ms = 0;
            }
            continue;
        }
        /* unhealthy: escalate at most once per grace period, and only once the window
         * has really expired since the last evidence or (re)start */
        uint32_t wait = s->backoff_ms > st->policy.grace_ms ? s->backoff_ms : st->policy.grace_ms;
        if (s->rung != KG_RUNG_HEALTHY && now_ms < s->rung_since_ms + wait) continue;
        if (s->connected && stalled <= s->window_ms) continue;

        switch (s->rung) {
        case KG_RUNG_HEALTHY:
            s->incidents++;
            s->svc_restarts = 1;
            s->rung = KG_RUNG_SVC_RESTART;
            push(out, max, &n, KG_ACT_RESTART_SVC, i, s->rung, stalled);
            break;
        case KG_RUNG_SVC_RESTART:
            if (s->svc_restarts < st->policy.svc_restarts_max) {
                s->svc_restarts++;
                push(out, max, &n, KG_ACT_RESTART_SVC, i, s->rung, stalled);
            } else {
                s->rung = KG_RUNG_GROUP_RESTART;
                push(out, max, &n, KG_ACT_RESTART_GROUP, i, s->rung, stalled);
            }
            break;
        case KG_RUNG_GROUP_RESTART:
            if (st->policy.degraded) {
                /* Boot-loop limit reached: keep the machine up and the healthy services
                 * running; retry only the failing service, backing off exponentially. */
                uint32_t b = s->backoff_ms ? s->backoff_ms * 2u : st->policy.grace_ms * 2u;
                s->backoff_ms = b > st->policy.backoff_max_ms ? st->policy.backoff_max_ms : b;
                push(out, max, &n, KG_ACT_RESTART_SVC, i, s->rung, stalled);
            } else {
                s->rung = KG_RUNG_RESET;
                st->stop_kicking = 1;
                push(out, max, &n, KG_ACT_STOP_KICKING, i, s->rung, stalled);
            }
            break;
        case KG_RUNG_RESET:
            break;
        }
        s->rung_since_ms = now_ms;
    }
    if (nact != NULL) *nact = n;
    return st->stop_kicking ? 0 : 1;
}

const char *kg_rung_name(kg_rung_t r)
{
    switch (r) {
    case KG_RUNG_HEALTHY: return "healthy";
    case KG_RUNG_SVC_RESTART: return "service-restart";
    case KG_RUNG_GROUP_RESTART: return "group-restart";
    case KG_RUNG_RESET: return "hardware-reset";
    }
    return "?";
}

const char *kg_act_name(kg_act_kind_t k)
{
    switch (k) {
    case KG_ACT_RESTART_SVC: return "restart-service";
    case KG_ACT_RESTART_GROUP: return "restart-group";
    case KG_ACT_STOP_KICKING: return "stop-kicking";
    case KG_ACT_RECOVERED: return "recovered";
    }
    return "?";
}
