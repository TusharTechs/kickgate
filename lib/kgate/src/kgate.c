/*
 * kgate client library (see <kgate/kgate.h>).
 *
 * If kickgated restarts, the descriptor goes stale; the library reopens and
 * re-registers transparently on the next call.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <devctl.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "kgate/kgate.h"

#define KG_MAX_HANDLES 8

static struct {
    int used, fd;
    struct kg_register_msg reg;
} H[KG_MAX_HANDLES];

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
    for (int h = 0; h < KG_MAX_HANDLES; h++) {
        if (H[h].used) continue;
        H[h].used = 1;
        H[h].fd = -1;
        memset(&H[h].reg, 0, sizeof H[h].reg);
        strncpy(H[h].reg.name, name, KG_NAME_MAX - 1);
        H[h].reg.window_ms = window_ms;
        H[h].reg.flags = flags;
        connect_handle(h);          /* failure is not fatal: retried on the next call */
        return h;
    }
    errno = ENFILE;
    return -1;
}

static int send(int h, int cmd, void *data, size_t n)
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

int kg_progress(int h, uint64_t work)
{
    struct kg_progress_msg m = { .work = work };
    return send(h, DCMD_KG_PROGRESS, &m, sizeof m);
}

int kg_heartbeat(int h) { return send(h, DCMD_KG_HEARTBEAT, NULL, 0); }

int kg_close(int h)
{
    if (h < 0 || h >= KG_MAX_HANDLES || !H[h].used) return -1;
    if (H[h].fd >= 0) close(H[h].fd);
    H[h].used = 0;
    return 0;
}
