/*
 * kgate client library (see <kgate/kgate.h>).
 *
 * If kickgated restarts, the descriptor goes stale; the library reopens and
 * re-registers transparently on the next call.
 * Calls are serialised with one mutex, so threads may share handles.
 *
 * Progress is coalesced: a service may call kg_progress() for every unit of work, but
 * at most one message per quarter of its window reaches kickgated (the first report,
 * and any report after a quiet quarter-window, go at once). Supervision only needs to
 * know that the counter advanced within the window, and the service is not made to
 * wait on the supervisor for every unit of work.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <devctl.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "kgate/kgate.h"

#define KG_MAX_HANDLES 8

static struct {
    int used, fd;
    struct kg_register_msg reg;
    uint64_t last_sent_ms;
} H[KG_MAX_HANDLES];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static int connect_handle(int h)
{
    if (H[h].fd >= 0) close(H[h].fd);
    H[h].fd = open(KG_PATH, O_WRONLY);
    if (H[h].fd < 0) return -1;
    int e = devctl(H[h].fd, DCMD_KG_REGISTER, &H[h].reg, sizeof H[h].reg, NULL);
    if (e != EOK) { close(H[h].fd); H[h].fd = -1; errno = e; return -1; }
    return 0;
}

int kg_register(const char *name, uint32_t window_ms, uint32_t flags)
{
    pthread_mutex_lock(&lock);
    for (int h = 0; h < KG_MAX_HANDLES; h++) {
        if (H[h].used) continue;
        H[h].used = 1;
        H[h].fd = -1;
        H[h].last_sent_ms = 0;
        memset(&H[h].reg, 0, sizeof H[h].reg);
        strncpy(H[h].reg.name, name, KG_NAME_MAX - 1);
        H[h].reg.window_ms = window_ms;
        H[h].reg.flags = flags;
        connect_handle(h);          /* failure is not fatal: retried on the next call */
        pthread_mutex_unlock(&lock);
        return h;
    }
    pthread_mutex_unlock(&lock);
    errno = ENFILE;
    return -1;
}

static int send_locked(int h, int cmd, void *data, size_t n)
{
    if (h < 0 || h >= KG_MAX_HANDLES || !H[h].used) { errno = EBADF; return -1; }
    for (int attempt = 0; attempt < 2; attempt++) {
        if (H[h].fd < 0 && connect_handle(h) != 0) return -1;
        int e = devctl(H[h].fd, cmd, data, n, NULL);
        if (e == EOK) return 0;
        if (e != EBADF && e != ENOENT && e != ESRCH && e != EPIPE) { errno = e; return -1; }
        close(H[h].fd);
        H[h].fd = -1;               /* daemon went away: reconnect once */
    }
    return -1;
}

static int send(int h, int cmd, void *data, size_t n)
{
    pthread_mutex_lock(&lock);
    int r = send_locked(h, cmd, data, n);
    int e = errno;
    pthread_mutex_unlock(&lock);
    errno = e;
    return r;
}

static uint64_t mono_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}

int kg_progress(int h, uint64_t work)
{
    if (h < 0 || h >= KG_MAX_HANDLES || !H[h].used) { errno = EBADF; return -1; }
    uint64_t now = mono_ms(), every = H[h].reg.window_ms / 4u;
    if (H[h].last_sent_ms != 0 && H[h].fd >= 0 && now - H[h].last_sent_ms < every) return 0;   /* coalesced */
    struct kg_progress_msg m = { .work = work };
    int r = send(h, DCMD_KG_PROGRESS, &m, sizeof m);
    if (r == 0) H[h].last_sent_ms = now;
    return r;
}

int kg_heartbeat(int h) { return send(h, DCMD_KG_HEARTBEAT, NULL, 0); }

int kg_close(int h)
{
    pthread_mutex_lock(&lock);
    if (h < 0 || h >= KG_MAX_HANDLES || !H[h].used) { pthread_mutex_unlock(&lock); return -1; }
    if (H[h].fd >= 0) close(H[h].fd);
    H[h].used = 0;
    pthread_mutex_unlock(&lock);
    return 0;
}
