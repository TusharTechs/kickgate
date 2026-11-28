/* Fuzz target for kgreport (lib/kgate/src/kgreport.c): the input is split into a
 * status document and history lines (any bytes), rendered as the plain-English
 * account and as metrics. Memory errors are caught by the sanitizers. */
#include "kgate/kgreport.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    char *buf = malloc(n + 1);
    if (buf == NULL) return 0;
    memcpy(buf, d, n);
    buf[n] = '\0';
    char *lines[64];
    int nl = 0;
    char *status = buf, *p = memchr(buf, '\n', n);
    if (p != NULL) {
        *p++ = '\0';
        while (p != NULL && *p && nl < 64) {
            lines[nl++] = p;
            p = strchr(p, '\n');
            if (p != NULL) *p++ = '\0';
        }
    }
    FILE *o = fopen("/dev/null", "w");
    if (o != NULL) {
        kgr_why(o, (n & 1) ? status : NULL, lines, nl, NULL);
        kgr_why(o, status, lines, nl, NULL);
        kgr_metrics(o, status, status, lines, nl);
        fclose(o);
    }
    char s[64], l[160];
    kgr_jstr(status, "name", s, sizeof s);
    kgr_jlist(status, "stalled", l, sizeof l);
    (void)kgr_jnum(status, "boot", 0);
    free(buf);
    return 0;
}
