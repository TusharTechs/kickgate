/*
 * Durable records: the reset cause must survive the reset it causes.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef KICKGATE_RECORD_H
#define KICKGATE_RECORD_H

#include <stddef.h>

/* Write the whole file atomically and durably: temp file, fsync, rename, fsync of the
 * directory, filesystem commit. Returns 0 on success. */
int kg_durable_write(const char *path, const char *data, size_t len);

/* Append one line (newline added) and fsync. Returns 0 on success. */
int kg_durable_append(const char *path, const char *line);

/* Read a small file into buf (NUL-terminated). Returns bytes read or -1. */
long kg_read_file(const char *path, char *buf, size_t cap);

#endif
