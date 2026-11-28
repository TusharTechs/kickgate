/*
 * kickgated — progress-gated watchdog supervisor for QNX OS 8.0.
 *
 * Services register on /dev/kickgate and report work progress (libkgate). A periodic
 * timer pulse, delivered at a priority above every supervised service, evaluates the
 * escalation ladder (ladder.c):
 *
 *   rung 0  several services stalled at once: find the thread taking the CPU from them
 *           (two /proc samples) and lower its priority; no restart if that is enough
 *   rung 1  restart the stalled service          (write "restart <comp>" to /dev/slm)
 *   rung 2  restart the service's group
 *   rung 3  write the reset cause durably, then stop kicking: the hardware watchdog
 *           (qwdtd, /dev/watchdog0) resets the machine
 *
 * After a watchdog reset the next boot reads the hardware's previous-reset flag and the
 * persisted cause, and appends a boot record. Consecutive watchdog resets beyond a limit
 * put the system in degraded mode: services keep being restarted, the machine keeps
 * running, and the operator is told why.
 *
 *   kickgated [-c config] [-m progress|heartbeat] [-p prio] [-P period_ms] [-t hw_timeout_ms]
 *             [-g grace_ms] [-R svc_restarts] [-L boot_loop_limit] [-S stable_ms]
 *             [-d record_dir] [-w /dev/watchdog0] [-s starve_min] [-D demote_prio] [-v]
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/mman.h>
#include <sys/neutrino.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <secpol/secpol.h>

#include "kgate/kgate.h"
#include "qwdt/qwdt.h"
#include "ladder.h"
#include "record.h"
#include "culprit.h"

#define MAX_GROUPS   8
#define MAX_CLIENTS  32
#define STATUS_MAX   4096

static struct {
    const char *config, *wdt_path, *dir;
    kg_mode_t mode;
    int prio, verbose, demote_prio;
    uint32_t starve_min, scan_ms;
    uint32_t period_ms, hw_timeout_ms, grace_ms, svc_restarts, boot_loop_limit, stable_ms;
} opt = {
    .config = "/system/etc/kickgate.conf", .wdt_path = "/dev/watchdog0", .dir = "/data/kickgate",
    .mode = KG_MODE_PROGRESS, .prio = 40, .period_ms = 500, .hw_timeout_ms = 6000,
    .grace_ms = 3000, .svc_restarts = 2, .boot_loop_limit = 3, .stable_ms = 60000,
    .starve_min = 2, .demote_prio = 1, .scan_ms = 200,
};

static kg_state_t st;
static struct { char name[KG_STR]; char comps[8][KG_STR]; int n; } groups[MAX_GROUPS];
static int ngroups;
static struct { RESMGR_OCB_T *ocb; int svc; pid_t pid; } clients[MAX_CLIENTS];
static int wdt_fd = -1;
static uint32_t boot_no, consec_wd_resets;
static int stable_written;
static uint64_t kicks, kick_failures;
static char path_cause[200], path_boot[200], path_hist[200];
static kg_culprit_t culprit;          /* last culprit found this boot (pid 0: none) */

/* ------------------------------------------------------------------ utils */

static uint64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static void logm(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "kickgated: ");
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

/* history.jsonl: one JSON object per event, fsync'd, readable by the operator */
static void hist(const char *fmt, ...)
{
    char body[512], line[640];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(body, sizeof body, fmt, ap);
    va_end(ap);
    snprintf(line, sizeof line, "{\"boot\":%u,\"uptime_ms\":%" PRIu64 ",%s}", boot_no, now_ms(), body);
    kg_durable_append(path_hist, line);
    if (opt.verbose) logm("%s", line);
}

/* --------------------------------------------------------------- config */

/* service, component and group names: [A-Za-z0-9_-], 1..KG_STR-1 characters. They are
 * written into slm commands, file names and JSON, so nothing else is accepted. */
static int valid_name(const char *n)
{
    size_t i = 0;
    for (; n[i] != '\0'; i++) {
        char c = n[i];
        if (i >= KG_STR - 1) return 0;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return 0;
    }
    return i > 0;
}

static int configured;     /* services listed in the config: only those may register */

static void trim(char *s)
{
    char *e = s + strlen(s);
    while (e > s && (e[-1] == '\n' || e[-1] == ' ' || e[-1] == '\r' || e[-1] == '\t')) *--e = '\0';
}

/* service <name> window=<ms> critical=<0|1> [component=<slm>] [group=<g>]
 * group <g> <comp> [<comp>...] */
static void load_config(void)
{
    FILE *f = fopen(opt.config, "r");
    if (f == NULL) { logm("no config %s: supervising services as they register", opt.config); return; }
    char line[256];
    while (fgets(line, sizeof line, f) != NULL) {
        trim(line);
        if (line[0] == '#' || line[0] == '\0') continue;
        char *save = NULL, *tok = strtok_r(line, " \t", &save);
        if (tok == NULL) continue;
        if (strcmp(tok, "service") == 0) {
            char *name = strtok_r(NULL, " \t", &save);
            if (name == NULL) continue;
            uint32_t window = 2000; int critical = 1; char comp[KG_STR] = "", grp[KG_STR] = "";
            for (char *kv; (kv = strtok_r(NULL, " \t", &save)) != NULL;) {
                if (strncmp(kv, "window=", 7) == 0) window = (uint32_t)strtoul(kv + 7, NULL, 0);
                else if (strncmp(kv, "critical=", 9) == 0) critical = atoi(kv + 9);
                else if (strncmp(kv, "component=", 10) == 0) snprintf(comp, sizeof comp, "%s", kv + 10);
                else if (strncmp(kv, "group=", 6) == 0) snprintf(grp, sizeof grp, "%s", kv + 6);
            }
            if (!valid_name(name) || (comp[0] && !valid_name(comp)) || (grp[0] && !valid_name(grp))) {
                logm("config: ignoring service line with an invalid name (allowed: A-Z a-z 0-9 _ -)");
                continue;
            }
            if (kg_add_service(&st, name, window, critical, comp, grp) >= 0) configured++;
        } else if (strcmp(tok, "group") == 0 && ngroups < MAX_GROUPS) {
            char *g = strtok_r(NULL, " \t", &save);
            if (g == NULL || !valid_name(g)) continue;
            snprintf(groups[ngroups].name, KG_STR, "%s", g);
            for (char *c; (c = strtok_r(NULL, " \t", &save)) != NULL && groups[ngroups].n < 8;)
                if (valid_name(c)) snprintf(groups[ngroups].comps[groups[ngroups].n++], KG_STR, "%s", c);
            ngroups++;
        }
    }
    fclose(f);
}

/* ---------------------------------------------------------------- actions */

/* Arm a timeout on the next blocking kernel call (one message to another server), so a
 * server that never replies cannot hold the supervisor past the watchdog timeout. */
static void bound_next_call(uint32_t ms)
{
    uint64_t ns = (uint64_t)ms * 1000000u;
    TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY, NULL, &ns, NULL);
}

static int slm_fd = -1;

static int slm_cmd(const char *verb, const char *comp)
{
    if (!valid_name(comp)) { logm("refusing slm command for invalid component name"); return -1; }
    char cmd[96];
    int n = snprintf(cmd, sizeof cmd, "%s %s\n", verb, comp);
    for (int attempt = 0; attempt < 2; attempt++) {
        if (slm_fd < 0) slm_fd = open("/dev/slm", O_WRONLY);
        if (slm_fd < 0) { logm("slm unavailable (%s): cannot %s %s", strerror(errno), verb, comp); return -1; }
        bound_next_call(1000);
        ssize_t w = write(slm_fd, cmd, (size_t)n);
        if (w == n) return 0;
        logm("slm %s %s: %s", verb, comp, w < 0 ? strerror(errno) : "short write");
        close(slm_fd);
        slm_fd = -1;
    }
    return -1;
}

static void restart_group(const kg_svc_t *s)
{
    for (int g = 0; g < ngroups; g++) {
        if (strcmp(groups[g].name, s->group) != 0) continue;
        for (int c = 0; c < groups[g].n; c++) slm_cmd("restart", groups[g].comps[c]);
        return;
    }
    slm_cmd("restart", s->component);   /* no group defined: the component is its own group */
}

/* JSON array of the names of the services in mask */
static void names_json(uint32_t mask, char *out, size_t cap)
{
    size_t o = 0;
    o += (size_t)snprintf(out + o, cap - o, "[");
    for (int i = 0; i < st.nsvc && o < cap; i++)
        if (mask >> i & 1u) o += (size_t)snprintf(out + o, cap - o, "%s\"%s\"", o > 1 ? "," : "", st.svc[i].name);
    if (o < cap) snprintf(out + o, cap - o, "]");
}

static void culprit_json(char *out, size_t cap)
{
    if (culprit.pid == 0) { snprintf(out, cap, "null"); return; }
    snprintf(out, cap, "{\"pid\":%d,\"tid\":%d,\"name\":\"%s\",\"priority\":%d,\"ran_ms\":%" PRIu64
             ",\"window_ms\":%" PRIu64 ",\"demoted_to\":%d}", (int)culprit.pid, culprit.tid, culprit.name,
             culprit.priority, culprit.ran_ns / 1000000u, culprit.window_ns / 1000000u, culprit.demoted_to);
}

static void write_cause(const kg_svc_t *s, const kg_action_t *a)
{
    char buf[1024], stalled[256], cul[256];
    names_json(a->stalled_mask, stalled, sizeof stalled);
    culprit_json(cul, sizeof cul);
    int n = snprintf(buf, sizeof buf,
        "{\"cause\":\"service-stalled\",\"service\":\"%s\",\"component\":\"%s\",\"group\":\"%s\","
        "\"stalled\":%s,\"culprit\":%s,"
        "\"mode\":\"%s\",\"stalled_ms\":%" PRIu64 ",\"window_ms\":%u,\"service_restarts\":%u,"
        "\"group_restarted\":true,\"last_work\":%" PRIu64 ",\"connected\":%s,\"boot\":%u,"
        "\"uptime_ms\":%" PRIu64 ",\"decision\":\"stopped kicking the hardware watchdog\"}\n",
        s->name, s->component, s->group, stalled, cul, opt.mode == KG_MODE_HEARTBEAT ? "heartbeat" : "progress",
        a->stalled_ms, s->window_ms, s->svc_restarts, s->work, s->connected ? "true" : "false",
        boot_no, now_ms());
    if (n < 0 || (size_t)n >= sizeof buf) { logm("cause record too long"); return; }
    if (kg_durable_write(path_cause, buf, (size_t)n) != 0) logm("cause record write failed: %s", strerror(errno));
}

/* several services stalled together: look for the thread that is taking the CPU */
static void starvation(const kg_action_t *a)
{
    pid_t pids[KG_MAX_SVCS];
    int np = 0;
    for (int i = 0; i < st.nsvc; i++) if ((a->stalled_mask >> i & 1u) && st.svc[i].pid > 0) pids[np++] = st.svc[i].pid;
    int floor = kg_min_priority(pids, np);
    if (floor <= 0) floor = 1;
    kg_culprit_t c;
    int r = kg_find_culprit(floor, NULL, 0, opt.scan_ms, &c);
    char stalled[256];
    names_json(a->stalled_mask, stalled, sizeof stalled);
    if (r == 1 && c.priority > opt.demote_prio && kg_demote(&c, opt.demote_prio) == 0) {
        culprit = c;
        char cul[256];
        culprit_json(cul, sizeof cul);
        hist("\"event\":\"simultaneous-stall\",\"stalled\":%s,\"culprit\":%s,\"action\":\"demoted\"", stalled, cul);
        logm("services %s stalled together: %s (pid %d tid %d, priority %d) ran %" PRIu64 " of %" PRIu64
             " ms; lowered to priority %d", stalled, c.name, (int)c.pid, c.tid, c.priority,
             c.ran_ns / 1000000u, c.window_ns / 1000000u, opt.demote_prio);
        kg_on_starvation_result(&st, 1, now_ms());
        return;
    }
    if (r == 1) {
        culprit = c;
        char cul[256];
        culprit_json(cul, sizeof cul);
        hist("\"event\":\"simultaneous-stall\",\"stalled\":%s,\"culprit\":%s,\"action\":\"demote-failed\",\"error\":\"%s\"",
             stalled, cul, strerror(errno));
    } else {
        hist("\"event\":\"simultaneous-stall\",\"stalled\":%s,\"culprit\":null,\"action\":\"none\",\"scan\":\"%s\"",
             stalled, r < 0 ? "proc-unavailable" : "no-thread-above-services");
    }
    kg_on_starvation_result(&st, 0, now_ms());
}

static void perform(const kg_action_t *a)
{
    char stalled[256];
    if (a->kind == KG_ACT_STARVATION) { starvation(a); return; }
    if (a->kind == KG_ACT_STARVATION_CLEARED) {
        names_json(a->stalled_mask, stalled, sizeof stalled);
        hist("\"event\":\"simultaneous-stall-cleared\",\"services\":%s,\"after_ms\":%" PRIu64 ",\"hardware_reset\":false",
             stalled, a->stalled_ms);
        return;
    }
    if (a->svc < 0 || a->svc >= st.nsvc) { logm("ignoring %s without a service", kg_act_name(a->kind)); return; }
    const kg_svc_t *s = &st.svc[a->svc];
    switch (a->kind) {
    case KG_ACT_RESTART_SVC:
        hist("\"event\":\"restart-service\",\"service\":\"%s\",\"stalled_ms\":%" PRIu64 ",\"attempt\":%u",
             s->name, a->stalled_ms, s->svc_restarts);
        slm_cmd("restart", s->component);
        break;
    case KG_ACT_RESTART_GROUP:
        hist("\"event\":\"restart-group\",\"service\":\"%s\",\"group\":\"%s\",\"stalled_ms\":%" PRIu64 ",\"degraded\":%s",
             s->name, s->group, a->stalled_ms, st.policy.degraded ? "true" : "false");
        restart_group(s);
        break;
    case KG_ACT_STOP_KICKING:
        write_cause(s, a);
        names_json(a->stalled_mask, stalled, sizeof stalled);
        hist("\"event\":\"stop-kicking\",\"service\":\"%s\",\"stalled\":%s,\"stalled_ms\":%" PRIu64,
             s->name, stalled, a->stalled_ms);
        logm("services %s still stalled after service and group restarts: stopping watchdog kicks", stalled);
        break;
    case KG_ACT_RECOVERED:
        hist("\"event\":\"recovered\",\"service\":\"%s\",\"at_rung\":\"%s\"", s->name, kg_rung_name(a->rung));
        break;
    default:
        break;
    }
}

static int wdt_open_and_arm(int arm)
{
    if (wdt_fd >= 0) close(wdt_fd);
    wdt_fd = qwdt_open(opt.wdt_path);
    if (wdt_fd < 0) return -1;
    if (arm) {
        struct qwdt_info in;
        if (qwdt_info(wdt_fd, &in) == 0 && in.status.armed) return 0;   /* already counting */
        return qwdt_arm(wdt_fd, opt.hw_timeout_ms);
    }
    return 0;
}

static void kick(void)
{
    static uint64_t failing_since;
    static int cause_written;
    if (wdt_fd >= 0) bound_next_call(opt.period_ms);
    if (wdt_fd >= 0 && qwdt_kick(wdt_fd) == 0) { kicks++; failing_since = 0; return; }
    /* qwdtd restarted (it adopts the running timer): reconnect and kick */
    if (wdt_open_and_arm(1) == 0 && qwdt_kick(wdt_fd) == 0) {
        kicks++;
        /* the driver was restarted (or the old connection broke): say whether the new
         * instance adopted the hardware timer that kept counting without it */
        struct qwdt_info in;
        int adopted = qwdt_info(wdt_fd, &in) == 0 && (in.status.flags & QWDT_F_ADOPTED) != 0;
        hist("\"event\":\"watchdog-driver-reconnected\",\"adopted_running_timer\":%s,\"missed_kicks\":%s",
             adopted ? "true" : "false", failing_since != 0 ? "true" : "false");
        failing_since = 0;
        return;
    }
    kick_failures++;
    uint64_t t = now_ms();
    if (failing_since == 0) {
        failing_since = t;
        hist("\"event\":\"watchdog-driver-unreachable\",\"path\":\"%s\"", opt.wdt_path);
    }
    /* The hardware timer keeps counting without us. Before it can act, record why. */
    if (!cause_written && t - failing_since >= opt.hw_timeout_ms / 2) {
        char buf[384];
        int n = snprintf(buf, sizeof buf,
            "{\"cause\":\"watchdog-driver-unavailable\",\"path\":\"%s\",\"unreachable_ms\":%" PRIu64
            ",\"boot\":%u,\"uptime_ms\":%" PRIu64 ",\"decision\":\"hardware watchdog left to expire\"}\n",
            opt.wdt_path, t - failing_since, boot_no, t);
        kg_durable_write(path_cause, buf, (size_t)n);
        hist("\"event\":\"cause-recorded\",\"cause\":\"watchdog-driver-unavailable\"");
        cause_written = 1;
    }
}

/* --------------------------------------------------------- periodic tick */

static int on_tick(message_context_t *ctp, int code, unsigned flags, void *handle)
{
    (void)ctp; (void)code; (void)flags; (void)handle;
    uint64_t t = now_ms();
    kg_action_t acts[KG_MAX_SVCS * 2];
    int n = 0;
    int do_kick = kg_evaluate(&st, t, acts, (int)(sizeof acts / sizeof acts[0]), &n);
    if (do_kick) kick();                 /* before any action: a culprit scan takes scan_ms */
    for (int i = 0; i < n && i < (int)(sizeof acts / sizeof acts[0]); i++) perform(&acts[i]);

    if (!stable_written && consec_wd_resets > 0 && t >= opt.stable_ms && do_kick) {
        /* ran healthy long enough after a watchdog reset: the boot loop is broken */
        int healthy = 1;
        for (int i = 0; i < st.nsvc; i++) if (st.svc[i].critical && st.svc[i].rung != KG_RUNG_HEALTHY) healthy = 0;
        if (healthy) {
            char buf[160];
            int len = snprintf(buf, sizeof buf, "{\"boots\":%u,\"consecutive_watchdog_resets\":0}\n", boot_no);
            kg_durable_write(path_boot, buf, (size_t)len);
            hist("\"event\":\"stable\",\"after_watchdog_resets\":%u", consec_wd_resets);
            stable_written = 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------ resource manager */

static int client_svc(RESMGR_OCB_T *ocb)
{
    for (int i = 0; i < MAX_CLIENTS; i++) if (clients[i].ocb == ocb) return clients[i].svc;
    return -1;
}

static int io_devctl(resmgr_context_t *ctp, io_devctl_t *msg, RESMGR_OCB_T *ocb)
{
    int stt = iofunc_devctl_default(ctp, msg, ocb);
    if (stt != _RESMGR_DEFAULT) return stt;
    void *data = _DEVCTL_DATA(msg->i);
    uint64_t t = now_ms();
    switch (msg->i.dcmd) {
    case DCMD_KG_REGISTER: {
        struct kg_register_msg r;
        if (msg->i.nbytes < sizeof r) return EINVAL;
        memcpy(&r, data, sizeof r);
        r.name[KG_NAME_MAX - 1] = '\0';
        if (!valid_name(r.name)) return EINVAL;
        int known = kg_find(&st, r.name);
        if (configured && known < 0) {
            static pid_t last_refused;      /* one record per refused process, not per retry */
            if (last_refused == ctp->info.pid) return EPERM;
            last_refused = ctp->info.pid;
            hist("\"event\":\"register-refused\",\"service\":\"%s\",\"pid\":%d,\"reason\":\"not in config\"",
                 r.name, ctp->info.pid);
            return EPERM;
        }
        if (known >= 0 && st.svc[known].connected && st.svc[known].pid != ctp->info.pid)
            hist("\"event\":\"register-replaces\",\"service\":\"%s\",\"old_pid\":%d,\"pid\":%d",
                 r.name, st.svc[known].pid, ctp->info.pid);
        int svc = kg_on_register(&st, r.name, r.window_ms, (r.flags & KG_CRITICAL) != 0, ctp->info.pid, t);
        if (svc < 0) return ENOSPC;
        int slot = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) if (clients[i].ocb == ocb || (slot < 0 && clients[i].ocb == NULL)) slot = i;
        if (slot < 0) return ENOSPC;
        clients[slot].ocb = ocb;
        clients[slot].svc = svc;
        clients[slot].pid = ctp->info.pid;
        hist("\"event\":\"register\",\"service\":\"%s\",\"pid\":%d", r.name, ctp->info.pid);
        break;
    }
    case DCMD_KG_PROGRESS: {
        struct kg_progress_msg p;
        int svc = client_svc(ocb);
        if (svc < 0 || msg->i.nbytes < sizeof p) return EINVAL;
        memcpy(&p, data, sizeof p);
        kg_on_progress(&st, svc, p.work, t);
        break;
    }
    case DCMD_KG_HEARTBEAT: {
        int svc = client_svc(ocb);
        if (svc < 0) return EINVAL;
        kg_on_heartbeat(&st, svc, t);
        break;
    }
    default:
        return ENOSYS;
    }
    memset(&msg->o, 0, sizeof msg->o);
    return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o);
}

/* the kernel tells us when a client closes or dies */
static int io_close_ocb(resmgr_context_t *ctp, void *reserved, RESMGR_OCB_T *ocb)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].ocb != ocb) continue;
        int svc = clients[i].svc;
        clients[i].ocb = NULL;
        /* a replaced instance closing late must not disconnect its successor */
        if (svc >= 0 && svc < st.nsvc && st.svc[svc].pid == clients[i].pid) {
            hist("\"event\":\"disconnect\",\"service\":\"%s\",\"pid\":%d", st.svc[svc].name, st.svc[svc].pid);
            kg_on_disconnect(&st, svc, now_ms());
        }
    }
    return iofunc_close_ocb_default(ctp, reserved, ocb);
}

static int render_status(char *buf, size_t cap)
{
    uint64_t t = now_ms();
    int n = snprintf(buf, cap, "{\"boot\":%u,\"priority\":%d,\"mode\":\"%s\",\"degraded\":%s,\"kicking\":%s,\"kicks\":%" PRIu64
                     ",\"kick_failures\":%" PRIu64 ",\"consecutive_watchdog_resets\":%u,\"services\":[",
                     boot_no, opt.prio, opt.mode == KG_MODE_HEARTBEAT ? "heartbeat" : "progress",
                     st.policy.degraded ? "true" : "false", st.stop_kicking ? "false" : "true",
                     kicks, kick_failures, consec_wd_resets);
    for (int i = 0; i < st.nsvc && n > 0 && (size_t)n < cap; i++) {
        const kg_svc_t *s = &st.svc[i];
        uint64_t last = opt.mode == KG_MODE_HEARTBEAT ? s->last_heartbeat_ms : s->last_progress_ms;
        n += snprintf(buf + n, cap - (size_t)n,
                      "%s{\"name\":\"%s\",\"pid\":%d,\"priority\":%d,\"connected\":%s,\"critical\":%s,\"window_ms\":%u,"
                      "\"since_progress_ms\":%" PRIu64 ",\"work\":%" PRIu64 ",\"rung\":\"%s\",\"incidents\":%u}",
                      i ? "," : "", s->name, s->pid, s->pid > 0 ? kg_min_priority((const pid_t *)&(pid_t){ (pid_t)s->pid }, 1) : 0,
                      s->connected ? "true" : "false", s->critical ? "true" : "false",
                      s->window_ms, t > last ? t - last : 0, s->work, kg_rung_name(s->rung), s->incidents);
    }
    char cul[256];
    culprit_json(cul, sizeof cul);
    if (n > 0 && (size_t)n < cap) n += snprintf(buf + n, cap - (size_t)n, "],\"culprit\":%s}\n", cul);
    return n;
}

static int io_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *ocb)
{
    int stt = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (stt != EOK) return stt;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) return ENOSYS;
    static char buf[STATUS_MAX];
    int len = render_status(buf, sizeof buf);
    if (len < 0) len = 0;
    if ((size_t)len >= sizeof buf) len = (int)sizeof buf - 1;
    off_t off = ocb->offset;
    size_t avail = off < len ? (size_t)(len - off) : 0;
    size_t nbytes = avail < msg->i.nbytes ? avail : msg->i.nbytes;
    if (nbytes > 0) {
        SETIOV(ctp->iov, buf + off, nbytes);
        ocb->offset += (off_t)nbytes;
        _IO_SET_READ_NBYTES(ctp, (int)nbytes);
        return _RESMGR_NPARTS(1);
    }
    _IO_SET_READ_NBYTES(ctp, 0);
    return _RESMGR_NPARTS(0);
}

/* ------------------------------------------------------------------ boot */

static void boot_accounting(void)
{
    mkdir(opt.dir, 0755);
    snprintf(path_cause, sizeof path_cause, "%s/cause.json", opt.dir);
    snprintf(path_boot, sizeof path_boot, "%s/boot.json", opt.dir);
    snprintf(path_hist, sizeof path_hist, "%s/history.jsonl", opt.dir);

    char buf[1024];
    unsigned boots = 0, consec = 0;
    if (kg_read_file(path_boot, buf, sizeof buf) > 0) {
        char *p = strstr(buf, "\"boots\":");
        if (p) boots = (unsigned)strtoul(p + 8, NULL, 10);
        p = strstr(buf, "\"consecutive_watchdog_resets\":");
        if (p) consec = (unsigned)strtoul(p + 30, NULL, 10);
    }
    /* A daemon restart within the same machine boot is not a new boot: /dev/shmem is RAM
     * and only a reboot clears it. */
    char marker[64];
    if (kg_read_file("/dev/shmem/kickgated.boot", marker, sizeof marker) > 0) {
        boot_no = (uint32_t)strtoul(marker, NULL, 10);
        consec_wd_resets = consec;
        if (opt.boot_loop_limit > 0 && consec >= opt.boot_loop_limit) st.policy.degraded = 1;
        for (int i = 0; i < 100 && wdt_open_and_arm(0) != 0; i++) usleep(100000);
        hist("\"event\":\"daemon-restart\",\"consecutive_watchdog_resets\":%u,\"degraded\":%s",
             consec, st.policy.degraded ? "true" : "false");
        logm("restarted within boot %u", boot_no);
        return;
    }
    boot_no = boots + 1;
    {
        char m[32];
        int ml = snprintf(m, sizeof m, "%u\n", boot_no);
        int mfd = open("/dev/shmem/kickgated.boot", O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (mfd >= 0) { if (write(mfd, m, (size_t)ml) != ml) logm("boot marker write failed"); close(mfd); }
    }

    int prev_wd = 0;
    for (int i = 0; i < 100 && wdt_open_and_arm(0) != 0; i++) usleep(100000);
    struct qwdt_info in;
    memset(&in, 0, sizeof in);
    if (wdt_fd >= 0 && qwdt_info(wdt_fd, &in) == 0) prev_wd = in.status.prev_reset != 0;

    /* The cause belongs to the boot that wrote it. Report it only if that boot is the one
     * that just ended, then move it aside so a later reset can never be blamed on it. */
    char cause[1024] = "null";
    char raw[1024];
    int have = kg_read_file(path_cause, raw, sizeof raw) > 0;
    unsigned cause_boot = 0;
    if (have) {
        trim(raw);
        char *b = strstr(raw, "\"boot\":");
        if (b) cause_boot = (unsigned)strtoul(b + 7, NULL, 10);
    }
    if (prev_wd) {
        consec++;
        if (have && cause_boot == boot_no - 1) snprintf(cause, sizeof cause, "%s", raw);
        else if (have) snprintf(cause, sizeof cause, "{\"cause\":\"unrecorded\",\"stale_record_from_boot\":%u}", cause_boot);
        else snprintf(cause, sizeof cause, "\"unrecorded\"");
        qwdt_clear_prev(wdt_fd);
    } else {
        consec = 0;
    }
    if (have) {
        char last[220];
        snprintf(last, sizeof last, "%s/last-cause.json", opt.dir);
        if (kg_durable_write(last, raw, strlen(raw)) == 0) unlink(path_cause);   /* if we stop in between, the
                                                                                   boot check above still applies */
    }
    consec_wd_resets = consec;
    if (opt.boot_loop_limit > 0 && consec >= opt.boot_loop_limit) st.policy.degraded = 1;

    int len = snprintf(buf, sizeof buf, "{\"boots\":%u,\"consecutive_watchdog_resets\":%u}\n", boot_no, consec);
    kg_durable_write(path_boot, buf, (size_t)len);
    hist("\"event\":\"boot\",\"previous_reset\":\"%s\",\"consecutive_watchdog_resets\":%u,\"degraded\":%s,\"previous_cause\":%s",
         prev_wd ? "watchdog" : "other", consec, st.policy.degraded ? "true" : "false", cause);
    logm("boot %u: previous reset %s, consecutive watchdog resets %u%s", boot_no,
         prev_wd ? "was the watchdog" : "was not the watchdog", consec, st.policy.degraded ? " -> DEGRADED MODE" : "");
}

int main(int argc, char **argv)
{
    int c;
    while ((c = getopt(argc, argv, "c:m:p:P:t:g:R:L:S:d:w:s:D:v")) != -1) {
        switch (c) {
        case 'c': opt.config = optarg; break;
        case 'm': opt.mode = strcmp(optarg, "heartbeat") == 0 ? KG_MODE_HEARTBEAT : KG_MODE_PROGRESS; break;
        case 'p': opt.prio = atoi(optarg); break;
        case 'P': opt.period_ms = (uint32_t)strtoul(optarg, NULL, 0); break;
        case 't': opt.hw_timeout_ms = (uint32_t)strtoul(optarg, NULL, 0); break;
        case 'g': opt.grace_ms = (uint32_t)strtoul(optarg, NULL, 0); break;
        case 'R': opt.svc_restarts = (uint32_t)strtoul(optarg, NULL, 0); break;
        case 'L': opt.boot_loop_limit = (uint32_t)strtoul(optarg, NULL, 0); break;
        case 'S': opt.stable_ms = (uint32_t)strtoul(optarg, NULL, 0); break;
        case 'd': opt.dir = optarg; break;
        case 'w': opt.wdt_path = optarg; break;
        case 's': opt.starve_min = (uint32_t)strtoul(optarg, NULL, 0); break;
        case 'D': opt.demote_prio = atoi(optarg); break;
        case 'v': opt.verbose++; break;
        default:
            fprintf(stderr, "usage: kickgated [-c cfg] [-m progress|heartbeat] [-p prio] [-P period_ms] [-t hw_timeout_ms]\n"
                            "                 [-g grace_ms] [-R svc_restarts] [-L boot_loop_limit] [-S stable_ms] [-d dir] [-w wdt]\n"
                            "                 [-s starve_min (0 = off)] [-D demote_prio] [-v]\n");
            return 2;
        }
    }
    struct sched_param sp = { .sched_priority = opt.prio };
    int e = pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
    if (e != EOK) { logm("cannot run at priority %d: %s", opt.prio, strerror(e)); return 1; }
    if (mlockall(MCL_CURRENT | MCL_FUTURE) != 0) logm("mlockall: %s (continuing; page faults may delay kicks)", strerror(errno));

    kg_policy_t pol = { .mode = opt.mode, .grace_ms = opt.grace_ms, .svc_restarts_max = opt.svc_restarts,
                         .starve_min = opt.starve_min };
    kg_init(&st, &pol, now_ms());
    load_config();
    boot_accounting();
    if (wdt_open_and_arm(1) != 0) logm("cannot arm %s: %s", opt.wdt_path, strerror(errno));

    /* Fixed priority: handling a client's message must not drop this thread to the
     * client's priority, or a low-priority service could delay the next kick. */
    int chid = ChannelCreate(_NTO_CHF_FIXED_PRIORITY | _NTO_CHF_UNBLOCK | _NTO_CHF_DISCONNECT);
    if (chid == -1) { logm("ChannelCreate: %s", strerror(errno)); return 1; }
    dispatch_t *dpp = dispatch_create_channel(chid, DISPATCH_FLAG_NOLOCK);
    if (dpp == NULL) { logm("dispatch_create_channel: %s", strerror(errno)); return 1; }
    static resmgr_connect_funcs_t cf;
    static resmgr_io_funcs_t io;
    static iofunc_attr_t attr;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &cf, _RESMGR_IO_NFUNCS, &io);
    io.devctl = io_devctl;
    io.read = io_read;
    io.close_ocb = io_close_ocb;
    iofunc_attr_init(&attr, S_IFCHR | 0666, NULL, NULL);
    resmgr_attr_t ra;
    memset(&ra, 0, sizeof ra);
    ra.nparts_max = 1;
    ra.msg_max_size = 1024;
    if (secpol_resmgr_attach(NULL, dpp, &ra, KG_PATH, _FTYPE_ANY, 0, &cf, &io, &attr, NULL) == -1) {
        logm("attach %s: %s", KG_PATH, strerror(errno));
        return 1;
    }

    /* periodic evaluation: a timer pulse delivered at our priority, above the services */
    int code = pulse_attach(dpp, MSG_FLAG_ALLOC_PULSE, 0, on_tick, NULL);
    int coid = message_connect(dpp, MSG_FLAG_SIDE_CHANNEL);
    struct sigevent ev;
    SIGEV_PULSE_INIT(&ev, coid, (short)opt.prio, (short)code, 0);
    timer_t tid;
    if (code == -1 || coid == -1 || timer_create(CLOCK_MONOTONIC, &ev, &tid) == -1) {
        logm("periodic timer: %s", strerror(errno));
        return 1;
    }
    struct itimerspec its = {
        .it_value = { .tv_sec = opt.period_ms / 1000, .tv_nsec = (long)(opt.period_ms % 1000) * 1000000L },
        .it_interval = { .tv_sec = opt.period_ms / 1000, .tv_nsec = (long)(opt.period_ms % 1000) * 1000000L },
    };
    timer_settime(tid, 0, &its, NULL);
    logm("supervising %d services, mode=%s, period=%u ms, watchdog=%u ms, priority=%d",
         st.nsvc, opt.mode == KG_MODE_HEARTBEAT ? "heartbeat" : "progress", opt.period_ms, opt.hw_timeout_ms, opt.prio);

    dispatch_context_t *ctp = dispatch_context_alloc(dpp);
    for (;;) {
        dispatch_context_t *n = dispatch_block(ctp);
        if (n == NULL) continue;
        ctp = n;
        dispatch_handler(ctp);
    }
}
