/*
 * qwdt: backend registry (used by watchdog daemons).
 * SPDX-License-Identifier: Apache-2.0
 */
#include <string.h>

#include "qwdt/qwdt.h"

const struct qwdt_backend *qwdt_backend_find(const char *name)
{
    static const struct qwdt_backend *const all[] = { &qwdt_backend_i6300esb, &qwdt_backend_soft };
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) {
        if (strcmp(all[i]->name, name) == 0) return all[i];
    }
    return NULL;
}
