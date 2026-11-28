/*
 * kgwebd — read-only HTTP telemetry for one Kickgate station.
 *
 *   GET /metrics       Prometheus text exposition (scrape it from a fleet server)
 *   GET /v1/status     kickgated's live status, as JSON
 *   GET /v1/why        the plain-English account (same as kgctl why)
 *   GET /v1/history    the last history records, as JSON  (?limit=1..1000, default 200)
 *   GET /v1/cause      this boot's reset decision and the previous boot's cause
 *
 * It never changes anything: there is no request that injects faults, restarts or
 * reconfigures. It serves one connection at a time with a 2 s timeout per connection,
 * at a priority below every supervised service, and drops root after binding (-u).
 *
 * The station name is -n, else the first line of <record_dir>/station.name, else the
 * hostname.
 *
 *   kgwebd [-a addr] [-p port] [-n station] [-d record_dir] [-P priority] [-u user] [-C]
 *     -C  add Access-Control-Allow-Origin: * (for a console served from another origin)
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <pwd.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "kgate/kgate.h"
#include "kgate/kgreport.h"

static struct {
    const char *addr, *station, *dir, *user;
    int port, prio, cors;
} opt = { .addr = "0.0.0.0", .dir = "/data/kickgate", .port = 8177, .prio = 5 };
static char station[64];

/* EPERM: the process exists but belongs to someone else (we run without root) */
static int alive(long pid) { return pid > 0 && (kill((pid_t)pid, 0) == 0 || errno == EPERM); }

static void sanitize(char *p)                     /* the name goes into JSON and labels */
{
    for (; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' || *p == '.')) *p = '_';
}

/* -n wins; otherwise <dir>/station.name (so identical images can be named), else hostname */
static void refresh_station(void)
{
    if (opt.station != NULL) return;
    char path[256], buf[64] = "";
    snprintf(path, sizeof path, "%s/station.name", opt.dir);
    FILE *f = fopen(path, "r");
    if (f != NULL) {
        if (fgets(buf, sizeof buf, f) != NULL) buf[strcspn(buf, "\r\n ")] = '\0';
        fclose(f);
    }
    if (buf[0] == '\0' && gethostname(buf, sizeof buf - 1) != 0) snprintf(buf, sizeof buf, "station");
    snprintf(station, sizeof station, "%s", buf);
    sanitize(station);
}

static int read_status(char *buf, size_t cap)
{
    int fd = open(KG_PATH, O_RDONLY);
    if (fd < 0) return -1;
    size_t off = 0;
    ssize_t n;
    while (off + 1 < cap && (n = read(fd, buf + off, cap - 1 - off)) > 0) off += (size_t)n;
    buf[off] = '\0';
    close(fd);
    while (off > 0 && (buf[off - 1] == '\n' || buf[off - 1] == ' ')) buf[--off] = '\0';
    return off > 0 ? 0 : -1;
}

/* a small file of our own JSON, trimmed; NULL if absent or not an object */
static char *read_json(const char *name, char *buf, size_t cap)
{
    char path[256];
    snprintf(path, sizeof path, "%s/%s", opt.dir, name);
    FILE *f = fopen(path, "r");
    if (f == NULL) return NULL;
    size_t n = fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = '\0';
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == ' ')) buf[--n] = '\0';
    return n > 1 && buf[0] == '{' && buf[n - 1] == '}' ? buf : NULL;
}

static int write_all(int fd, const char *p, size_t n)
{
    while (n > 0) {
        ssize_t w = write(fd, p, n);
        if (w <= 0) return -1;
        p += w;
        n -= (size_t)w;
    }
    return 0;
}

/* Headers only; the body follows on the same connection and ends when it closes
 * (no Content-Length: valid HTTP/1.1, and no buffer to size). */
static int respond(int fd, int code, const char *reason, const char *type)
{
    char h[512];
    int n = snprintf(h, sizeof h,
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nCache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\n%sConnection: close\r\n\r\n",
        code, reason, type, opt.cors ? "Access-Control-Allow-Origin: *\r\n" : "");
    return n > 0 ? write_all(fd, h, (size_t)n) : -1;
}

static long query_long(const char *q, const char *key, long dflt, long lo, long hi)
{
    if (q == NULL) return dflt;
    size_t kl = strlen(key);
    for (const char *p = q; p != NULL && *p; p = strchr(p, '&') ? strchr(p, '&') + 1 : NULL) {
        if (strncmp(p, key, kl) == 0 && p[kl] == '=') {
            long v = strtol(p + kl + 1, NULL, 10);
            return v < lo ? lo : v > hi ? hi : v;
        }
    }
    return dflt;
}

static void serve(int fd)
{
    char req[2048];
    size_t got = 0;
    while (got + 1 < sizeof req) {
        ssize_t r = read(fd, req + got, sizeof req - 1 - got);
        if (r <= 0) return;                       /* timeout or close */
        got += (size_t)r;
        req[got] = '\0';
        if (strstr(req, "\r\n\r\n") != NULL || strstr(req, "\n\n") != NULL) break;
    }
    char method[8], target[512];
    if (sscanf(req, "%7s %511s", method, target) != 2) { respond(fd, 400, "Bad Request", "text/plain"); return; }
    int head = strcmp(method, "HEAD") == 0;
    if (!head && strcmp(method, "GET") != 0) { respond(fd, 405, "Method Not Allowed", "text/plain"); return; }
    char *query = strchr(target, '?');
    if (query != NULL) *query++ = '\0';

    enum { R_METRICS, R_STATUS, R_WHY, R_HISTORY, R_CAUSE, R_INDEX, R_NONE } route = R_NONE;
    static const char *const paths[] = { "/metrics", "/v1/status", "/v1/why", "/v1/history", "/v1/cause", "/" };
    for (int r = 0; r < R_NONE; r++) if (strcmp(target, paths[r]) == 0) route = r;
    const char *type = route == R_METRICS ? "text/plain; version=0.0.4; charset=utf-8"
                     : (route == R_WHY || route == R_INDEX || route == R_NONE) ? "text/plain; charset=utf-8"
                     : "application/json";
    if (respond(fd, route == R_NONE ? 404 : 200, route == R_NONE ? "Not Found" : "OK", type) != 0 || head) return;

    refresh_station();
    FILE *o = fdopen(dup(fd), "w");
    if (o == NULL) return;
    char st[4096], path[256];
    snprintf(path, sizeof path, "%s/history.jsonl", opt.dir);
    char **lines = NULL;
    int n = 0;
    switch (route) {
    case R_METRICS:
        n = kgr_load_lines(path, &lines, 4096, NULL);
        kgr_metrics(o, station, read_status(st, sizeof st) == 0 ? st : NULL, lines, n);
        break;
    case R_STATUS: {
        int have = read_status(st, sizeof st) == 0 && st[0] == '{';
        const char *cp = have ? strstr(st, "\"culprit\":{") : NULL;
        long cpid = cp != NULL ? kgr_jnum(cp, "pid", 0) : 0;
        fprintf(o, "{\"station\":\"%s\",\"culprit_alive\":%s,\"kickgated\":%s}\n", station,
                cpid > 0 ? (alive(cpid) ? "true" : "false") : "null", have ? st : "null");
        break;
    }
    case R_WHY:
        n = kgr_load_lines(path, &lines, 512, NULL);
        kgr_why(o, read_status(st, sizeof st) == 0 ? st : NULL, lines, n, alive);
        break;
    case R_HISTORY: {
        long limit = query_long(query, "limit", 200, 1, 1000), total = 0;
        n = kgr_load_lines(path, &lines, (int)limit, &total);
        fprintf(o, "{\"station\":\"%s\",\"total\":%ld,\"records\":[", station, total);
        int first = 1;
        for (int i = 0; i < n; i++) {
            char *l = lines[i];
            size_t ll = strlen(l);
            while (ll > 0 && (l[ll - 1] == '\n' || l[ll - 1] == '\r' || l[ll - 1] == ' ')) l[--ll] = '\0';
            if (ll < 2 || l[0] != '{' || l[ll - 1] != '}') continue;   /* skip a torn line */
            fprintf(o, "%s\n%s", first ? "" : ",", l);
            first = 0;
        }
        fprintf(o, "]}\n");
        break;
    }
    case R_CAUSE: {
        char a[1024], b[1024];
        const char *now = read_json("cause.json", a, sizeof a), *prev = read_json("last-cause.json", b, sizeof b);
        fprintf(o, "{\"station\":\"%s\",\"this_boot\":%s,\"previous_boot\":%s}\n", station, now ? now : "null", prev ? prev : "null");
        break;
    }
    case R_INDEX:
        fprintf(o, "kgwebd: Kickgate station %s (read-only)\n/metrics\n/v1/status\n/v1/why\n/v1/history?limit=200\n/v1/cause\n", station);
        break;
    default:
        fprintf(o, "not found\n");
        break;
    }
    kgr_free_lines(lines, n);
    fclose(o);
}

int main(int argc, char **argv)
{
    int c;
    while ((c = getopt(argc, argv, "a:p:n:d:P:u:C")) != -1) {
        switch (c) {
        case 'a': opt.addr = optarg; break;
        case 'p': opt.port = atoi(optarg); break;
        case 'n': opt.station = optarg; break;
        case 'd': opt.dir = optarg; break;
        case 'P': opt.prio = atoi(optarg); break;
        case 'u': opt.user = optarg; break;
        case 'C': opt.cors = 1; break;
        default:
            fprintf(stderr, "usage: kgwebd [-a addr] [-p port] [-n station] [-d dir] [-P prio] [-u user] [-C]\n");
            return 2;
        }
    }
    if (opt.station != NULL) { snprintf(station, sizeof station, "%s", opt.station); sanitize(station); }
    refresh_station();

    struct sched_param sp = { .sched_priority = opt.prio };
    int e = pthread_setschedparam(pthread_self(), SCHED_RR, &sp);
    if (e != EOK) fprintf(stderr, "kgwebd: priority %d: %s\n", opt.prio, strerror(e));
    signal(SIGPIPE, SIG_IGN);

    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) { perror("kgwebd: socket"); return 1; }
    int one = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)opt.port);
    if (inet_pton(AF_INET, opt.addr, &a.sin_addr) != 1) { fprintf(stderr, "kgwebd: bad address %s\n", opt.addr); return 2; }
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0 || listen(s, 8) != 0) { perror("kgwebd: bind"); return 1; }

    if (opt.user != NULL && getuid() == 0) {        /* nothing below needs root */
        struct passwd *pw = getpwnam(opt.user);
        if (pw == NULL || setgid(pw->pw_gid) != 0 || setuid(pw->pw_uid) != 0) {
            fprintf(stderr, "kgwebd: cannot drop to user %s\n", opt.user);
            return 1;
        }
    }
    fprintf(stderr, "kgwebd: station %s on %s:%d (read-only)%s\n", station, opt.addr, opt.port, opt.cors ? ", CORS on" : "");

    for (;;) {
        int fd = accept(s, NULL, NULL);
        if (fd < 0) { if (errno != EINTR) usleep(100000); continue; }
        struct timeval tv = { 2, 0 };
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
        serve(fd);
        close(fd);
    }
}
