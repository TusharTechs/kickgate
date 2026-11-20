/*
 * Durable records (see record.h).
 *
 * E1 showed that a record written with fsync + rename alone was missing after a
 * watchdog reset on the qnx6 /data partition in 5 of 5 runs; adding the directory
 * fsync and a filesystem commit made it survive in 5 of 5.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "record.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void sync_dir_of(const char *path)
{
    char dir[256];
    snprintf(dir, sizeof dir, "%s", path);
    char *slash = strrchr(dir, '/');
    if (slash == NULL) snprintf(dir, sizeof dir, ".");
    else if (slash == dir) dir[1] = '\0';
    else *slash = '\0';
    int dfd = open(dir, O_RDONLY);
    if (dfd >= 0) { fsync(dfd); close(dfd); }
}

int kg_durable_write(const char *path, const char *data, size_t len)
{
    char tmp[300];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return -1;
    size_t off = 0;
    while (off < len) {
        ssize_t w = write(fd, data + off, len - off);
        if (w < 0) { if (errno == EINTR) continue; close(fd); return -1; }
        off += (size_t)w;
    }
    if (fsync(fd) != 0) { close(fd); return -1; }
    close(fd);
    if (rename(tmp, path) != 0) return -1;
    sync_dir_of(path);
    sync();
    return 0;
}

int kg_durable_append(const char *path, const char *line)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) return -1;
    size_t n = strlen(line);
    int rc = 0;
    if (write(fd, line, n) != (ssize_t)n || write(fd, "\n", 1) != 1) rc = -1;
    if (fsync(fd) != 0) rc = -1;
    close(fd);
    return rc;
}

long kg_read_file(const char *path, char *buf, size_t cap)
{
    if (cap == 0) return -1;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    ssize_t n = read(fd, buf, cap - 1);
    close(fd);
    if (n < 0) return -1;
    buf[n] = '\0';
    return (long)n;
}
