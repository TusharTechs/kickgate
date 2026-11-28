/*
 * kgreport — operator reports built from kickgated's status JSON (read from
 * /dev/kickgate) and its history lines (history.jsonl). No OS calls.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef KGATE_KGREPORT_H
#define KGATE_KGREPORT_H

#include <stddef.h>
#include <stdio.h>

/* lookups in kickgated's own fixed JSON format */
int  kgr_jstr(const char *j, const char *key, char *out, size_t cap);
long kgr_jnum(const char *j, const char *key, long dflt);
void kgr_jlist(const char *j, const char *key, char *out, size_t cap);   /* "a, b and c" */

/* Plain-English account: what is true now, why this boot started, what was done.
 * status may be NULL (kickgated not running); lines are history lines, oldest first;
 * alive(pid) says whether a process still exists (may be NULL). */
void kgr_why(FILE *out, const char *status, char *const *lines, int n, int (*alive)(long pid));

/* Prometheus text exposition (version 0.0.4) of the status and history. */
void kgr_metrics(FILE *out, const char *station, const char *status, char *const *lines, int n);

/* The last `max` lines of a history file, oldest first; *total (optional) receives the
 * number of lines in the file. Caller frees with kgr_free_lines. */
int  kgr_load_lines(const char *path, char ***lines, int max, long *total);
void kgr_free_lines(char **lines, int n);

#endif
