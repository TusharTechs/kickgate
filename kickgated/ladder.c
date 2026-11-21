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
        out[*n].stalled_mask = 0;
        out[*n].kind = k;
        out[*n].svc = svc;
        out[*n].rung = r;
        out[*n].stalled_ms = stalled;
    }
    (*n)++;
}

static int unhealthy(const kg_state_t *st, const kg_svc_t *s, uint64_t now_ms, uint64_t *stalled_out)
{
    uint64_t last = last_evidence(st, s);
    uint64_t stalled = now_ms > last ? now_ms - last : 0;
    if (stalled_out != NULL) *stalled_out = stalled;
    int healthy = s->connected && stalled <= s->window_ms;
    /* Leaving an incident needs real work after the last action: a restarted
     * instance that registers but never completes work is still stalled. */
    if (healthy && s->rung != KG_RUNG_HEALTHY && !evidence_after(st, s, s->rung_since_ms)) healthy = 0;
    return !healthy;
}

/* unhealthy and allowed to escalate now */
static int due(const kg_state_t *st, const kg_svc_t *s, uint64_t now_ms)
{
    uint64_t stalled;
    if (!unhealthy(st, s, now_ms, &stalled)) return 0;
    uint32_t wait = s->backoff_ms > st->policy.grace_ms ? s->backoff_ms : st->policy.grace_ms;
    if (s->rung != KG_RUNG_HEALTHY && now_ms < s->rung_since_ms + wait) return 0;
    if (s->connected && stalled <= s->window_ms) return 0;
    return 1;
}

static int popcount32(uint32_t m)
{
    int n = 0;
    for (; m; m &= m - 1u) n++;
    return n;
}

void kg_on_starvation_result(kg_state_t *st, int demoted, uint64_t now_ms)
{
    if (!demoted) st->starve_hold_until_ms = now_ms;   /* nothing to demote: escalate normally */
}

int kg_evaluate(kg_state_t *st, uint64_t now_ms, kg_action_t *out, int max, int *nact)
{
    int n = 0;
    if (st->stop_kicking) {             /* decided: the hardware reset is coming; say it once */
        if (nact != NULL) *nact = 0;
        return 0;
    }

    /* sick: unhealthy; ready: allowed to escalate now; co: stalled for at least half
     * its window (a service that is not yet due but is clearly not working either) */
    uint32_t sick = 0, ready = 0, co = 0;
    for (int i = 0; i < st->nsvc; i++) {
        const kg_svc_t *s = &st->svc[i];
        if (!s->critical || s->window_ms == 0) continue;
        uint64_t stalled;
        if (unhealthy(st, s, now_ms, &stalled)) sick |= 1u << i;
        if (due(st, s, now_ms)) ready |= 1u << i;
        if ((sick >> i & 1u) || stalled * 2u >= s->window_ms) co |= 1u << i;
    }

    /* Starvation episode: ended once every service in it did real work again. */
    if (st->starve_mask != 0) {
        int all_back = 1;
        for (int i = 0; i < st->nsvc; i++)
            if ((st->starve_mask >> i & 1u) && !evidence_after(st, &st->svc[i], st->starve_since_ms)) all_back = 0;
        if (all_back) {
            push(out, max, &n, KG_ACT_STARVATION_CLEARED, -1, KG_RUNG_HEALTHY, now_ms - st->starve_since_ms);
            if (n <= max) out[n - 1].stalled_mask = st->starve_mask;
            st->starve_mask = 0;
            st->starve_hold_until_ms = 0;
        } else if (sick == 0) {
            st->starve_mask = 0;        /* healthy again by other means */
            st->starve_hold_until_ms = 0;
        }
    }
    /* A service is due for its first action while others have stopped working too:
     * before restarting anything, ask the daemon to look for a CPU hog above them.
     * Once per episode. */
    if (st->policy.starve_min >= 2 && st->starve_mask == 0 && popcount32(co) >= (int)st->policy.starve_min) {
        int first = -1;
        for (int i = 0; i < st->nsvc && first < 0; i++)
            if ((ready >> i & 1u) && st->svc[i].rung == KG_RUNG_HEALTHY) first = i;
        if (first >= 0) {
            st->starve_mask = co;
            st->starve_since_ms = now_ms;
            st->starve_hold_until_ms = now_ms + st->policy.grace_ms;
            uint64_t stalled = 0;
            unhealthy(st, &st->svc[first], now_ms, &stalled);
            push(out, max, &n, KG_ACT_STARVATION, first, KG_RUNG_HEALTHY, stalled);
            if (n <= max) out[n - 1].stalled_mask = co;
            if (nact != NULL) *nact = n;
            return 1;
        }
    }

    for (int i = 0; i < st->nsvc; i++) {
        kg_svc_t *s = &st->svc[i];
        if (!s->critical || s->window_ms == 0) continue;
        uint64_t stalled;
        if (!unhealthy(st, s, now_ms, &stalled)) {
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
        if (!(ready >> i & 1u)) continue;
        if ((st->starve_mask >> i & 1u) && now_ms < st->starve_hold_until_ms) continue;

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
                if (n <= max) out[n - 1].stalled_mask = sick;
            }
            break;
        case KG_RUNG_RESET:
            break;
        }
        s->rung_since_ms = now_ms;
        if (st->stop_kicking) break;    /* one decision, one record */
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
    case KG_ACT_STARVATION: return "simultaneous-stall";
    case KG_ACT_STARVATION_CLEARED: return "simultaneous-stall-cleared";
    }
    return "?";
}
