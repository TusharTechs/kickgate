/* A small driver for the fuzz targets where libFuzzer is not available (for example
 * Apple clang): seeded random inputs, plus every file named on the command line.
 *   ./fuzz_x [-n iterations] [-s seed] [files...] */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n);

static uint64_t rng = 88172645463325252ull;
static uint64_t next(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

int main(int argc, char **argv)
{
    long iters = 200000;
    int a = 1;
    for (; a < argc && argv[a][0] == '-'; a++) {
        if (strcmp(argv[a], "-n") == 0 && a + 1 < argc) iters = atol(argv[++a]);
        else if (strcmp(argv[a], "-s") == 0 && a + 1 < argc) rng = strtoull(argv[++a], NULL, 10) | 1u;
    }
    for (; a < argc; a++) {
        FILE *f = fopen(argv[a], "rb");
        if (!f) continue;
        static uint8_t buf[1 << 16];
        size_t n = fread(buf, 1, sizeof buf, f);
        fclose(f);
        LLVMFuzzerTestOneInput(buf, n);
    }
    static const char *frag[] = { "{\"boot\":", "\"event\":\"", "simultaneous-stall", "\"stalled\":[\"", "\",\"", "]",
        "\"culprit\":{\"pid\":", "\"name\":\"", "\"priority\":", "\"demoted_to\":", "}", "\"rung\":\"", "healthy",
        "\"kicking\":true", "\"degraded\":true", "{\"name\":\"", "\"connected\":", "\n", "\"action\":\"demoted\"",
        "stop-kicking", "restart-group", "\"previous_reset\":\"watchdog\"", "\"previous_cause\":", "boot", "\\", "\"" };
    uint8_t in[4096];
    for (long i = 0; i < iters; i++) {
        size_t n = next() % sizeof in;
        if (next() & 1) {                     /* structured: JSON-ish fragments */
            size_t o = 0;
            while (o < n) {
                const char *f = frag[next() % (sizeof frag / sizeof frag[0])];
                size_t l = strlen(f);
                if (o + l > n) break;
                memcpy(in + o, f, l); o += l;
                if (next() % 4 == 0 && o < n) in[o++] = (uint8_t)('0' + next() % 10);
            }
            n = o;
        } else {
            for (size_t k = 0; k < n; k++) in[k] = (uint8_t)next();
        }
        LLVMFuzzerTestOneInput(in, n);
    }
    printf("%s: %ld inputs, no failure\n", argv[0], iters);
    return 0;
}
