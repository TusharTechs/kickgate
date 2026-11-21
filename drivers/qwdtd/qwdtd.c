/*
 * qwdtd — watchdog resource manager for QNX OS 8.0.
 *
 * Serves /dev/watchdog<N>. Clients arm, kick and query a hardware watchdog through
 * devctl() (see <qwdt/qwdt.h>). The daemon is an ordinary restartable process: if it
 * is killed while the hardware timer runs, the timer keeps counting; a new instance
 * adopts the running timer instead of stopping or reprogramming it, so the machine is
 * protected across the death of the component that drives the watchdog.
 *
 *   qwdtd [-b i6300esb|soft] [-n /dev/watchdog0] [-p priority] [-v]
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <secpol/secpol.h>

#include "qwdt/qwdt.h"

static const struct qwdt_backend *be;
static void *be_ctx;
static struct qwdt_info info;
static char state_path[128];
static int verbose;

static void logm(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "qwdtd: ");
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

/* The timeout is not readable from the hardware; keep it in RAM-backed /dev/shmem so a
 * restarted daemon still knows it. It does not survive a reboot (nor should it). */
static void state_save(void)
{
    FILE *f = fopen(state_path, "w");
    if (f == NULL) return;
    fprintf(f, "%u %u\n", info.status.armed, info.status.timeout_ms);
    fclose(f);
}

static void state_load(void)
{
    FILE *f = fopen(state_path, "r");
    if (f == NULL) return;
    unsigned armed = 0, t = 0;
    if (fscanf(f, "%u %u", &armed, &t) == 2) info.status.timeout_ms = t;
    fclose(f);
}

/* One owner at a time: the client that armed the timer, or after a restart of this
 * daemon (timer adopted) the first client that kicks it. Others may only read status.
 * Closing does not stop the timer: a supervisor that dies must not disarm it. */
static RESMGR_OCB_T *owner;
static pid_t owner_pid;

static int owns(resmgr_context_t *ctp, RESMGR_OCB_T *ocb, int claim)
{
    if (owner == ocb) return 1;
    if (owner == NULL && claim) { owner = ocb; owner_pid = ctp->info.pid; return 1; }
    return 0;
}

static int io_close_ocb(resmgr_context_t *ctp, void *reserved, RESMGR_OCB_T *ocb)
{
    if (owner == ocb) {
        logm("owner pid %d closed; timer %s", owner_pid, info.status.armed ? "keeps counting" : "is stopped");
        owner = NULL;
        owner_pid = 0;
    }
    return iofunc_close_ocb_default(ctp, reserved, ocb);
}

static int io_devctl(resmgr_context_t *ctp, io_devctl_t *msg, RESMGR_OCB_T *ocb)
{
    int st = iofunc_devctl_default(ctp, msg, ocb);
    if (st != _RESMGR_DEFAULT) return st;

    void *data = _DEVCTL_DATA(msg->i);
    size_t nbytes = 0;
    int rc = EOK;

    switch (msg->i.dcmd) {
    case DCMD_QWDT_GETINFO: {
        int was = 0;
        if (be->prev_reset(be_ctx, &was) == 0) info.status.prev_reset = (uint32_t)was;
        int running = 0;
        if (be->is_running(be_ctx, &running) == 0) info.status.armed = (uint32_t)running;
        memcpy(data, &info, sizeof info);
        nbytes = sizeof info;
        break;
    }
    case DCMD_QWDT_ARM: {
        uint32_t t = 0;
        if (msg->i.nbytes < sizeof t) { rc = EINVAL; break; }
        memcpy(&t, data, sizeof t);
        if (t < be->min_timeout_ms || t > be->max_timeout_ms) { rc = ERANGE; break; }
        if (!owns(ctp, ocb, 1)) { rc = EBUSY; break; }
        if (be->arm(be_ctx, t) != 0) { rc = errno ? errno : EIO; break; }
        info.status.armed = 1;
        info.status.timeout_ms = t;
        info.status.flags &= ~QWDT_F_ADOPTED;
        state_save();
        if (verbose) logm("armed timeout=%u ms (pid %d)", t, ctp->info.pid);
        break;
    }
    case DCMD_QWDT_KICK:
        if (!owns(ctp, ocb, info.status.armed != 0)) { rc = EPERM; break; }
        if (be->kick(be_ctx) != 0) { rc = EIO; break; }
        info.kicks++;
        break;
    case DCMD_QWDT_DISARM:
        if (!owns(ctp, ocb, 0)) { rc = EPERM; break; }
        if (be->disarm(be_ctx) != 0) { rc = EIO; break; }
        info.status.armed = 0;
        state_save();
        logm("disarmed (pid %d)", ctp->info.pid);
        break;
    case DCMD_QWDT_CLEAR_PREV:
        if (owner != NULL && owner != ocb) { rc = EPERM; break; }
        if (be->clear_prev_reset(be_ctx) != 0) { rc = EIO; break; }
        info.status.prev_reset = 0;
        break;
    default:
        return ENOSYS;
    }
    if (rc != EOK) return rc;
    memset(&msg->o, 0, sizeof msg->o);
    msg->o.ret_val = 0;
    msg->o.nbytes = (uint32_t)nbytes;
    return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o + nbytes);
}

int main(int argc, char **argv)
{
    const char *bname = "i6300esb", *path = "/dev/watchdog0";
    int prio = 0, opt;
    while ((opt = getopt(argc, argv, "b:n:p:v")) != -1) {
        switch (opt) {
        case 'b': bname = optarg; break;
        case 'n': path = optarg; break;
        case 'p': prio = atoi(optarg); break;
        case 'v': verbose++; break;
        default:
            fprintf(stderr, "usage: qwdtd [-b i6300esb|soft] [-n path] [-p prio] [-v]\n");
            return 2;
        }
    }
    be = qwdt_backend_find(bname);
    if (be == NULL) { logm("unknown backend '%s'", bname); return 2; }
    if (prio > 0) {
        struct sched_param sp = { .sched_priority = prio };
        pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
    }
    if (be->open(&be_ctx) != 0) { logm("backend %s: open failed: %s", bname, strerror(errno)); return 1; }

    snprintf(info.backend, sizeof info.backend, "%s", be->name);
    info.api_version = QWDT_API_VERSION;
    info.min_timeout_ms = be->min_timeout_ms;
    info.max_timeout_ms = be->max_timeout_ms;
    info.status.flags = (strcmp(be->name, "soft") != 0) ? QWDT_F_HARDWARE : 0;
    const char *base = strrchr(path, '/');
    snprintf(state_path, sizeof state_path, "/dev/shmem/qwdtd-%s.state", base ? base + 1 : "watchdog");

    int running = 0, was = 0;
    be->is_running(be_ctx, &running);
    be->prev_reset(be_ctx, &was);
    info.status.prev_reset = (uint32_t)was;
    if (running) {
        /* A previous instance armed the timer. Keep it running and keep its timeout. */
        state_load();
        info.status.armed = 1;
        info.status.flags |= QWDT_F_ADOPTED;
        logm("adopted running watchdog (timeout %u ms)", info.status.timeout_ms);
    }
    logm("backend=%s path=%s prev_reset=%d", be->name, path, was);

    dispatch_t *dpp = dispatch_create_channel(-1, DISPATCH_FLAG_NOLOCK);
    if (dpp == NULL) { logm("dispatch_create_channel: %s", strerror(errno)); return 1; }
    static resmgr_connect_funcs_t cfuncs;
    static resmgr_io_funcs_t iofuncs;
    static iofunc_attr_t attr;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &cfuncs, _RESMGR_IO_NFUNCS, &iofuncs);
    iofuncs.devctl = io_devctl;
    iofuncs.close_ocb = io_close_ocb;
    iofunc_attr_init(&attr, S_IFCHR | 0600, NULL, NULL);
    resmgr_attr_t rattr;
    memset(&rattr, 0, sizeof rattr);
    rattr.nparts_max = 1;
    rattr.msg_max_size = 512;
    /* permissions/ownership of the path may be set by the system security policy */
    if (secpol_resmgr_attach(NULL, dpp, &rattr, path, _FTYPE_ANY, 0, &cfuncs, &iofuncs, &attr, NULL) == -1) {
        logm("attach %s: %s", path, strerror(errno));
        return 1;
    }
    dispatch_context_t *ctp = dispatch_context_alloc(dpp);
    for (;;) {
        dispatch_context_t *n = dispatch_block(ctp);
        if (n == NULL) continue;
        ctp = n;
        dispatch_handler(ctp);
    }
}
