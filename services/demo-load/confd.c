/*
 * confd — a stand-in configuration server: a resource manager at /dev/confd whose
 * worker does an expensive computation for every read. Under QNX priority inheritance
 * the worker runs each request at the client's priority, so a client flooding it at a
 * high priority makes confd look like the CPU hog. Used to test that Kickgate's culprit
 * scan follows the server back to the client (confq) instead of lowering the server.
 *
 *   confd [-p priority]          (its own priority while idle; default 10)
 * SPDX-License-Identifier: Apache-2.0
 */
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <unistd.h>

static int io_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *ocb)
{
    int st = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (st != EOK) return st;
    volatile unsigned long x = 0;                       /* "render the configuration" */
    for (unsigned long i = 0; i < 20000000ul; i++) x += i * 2654435761u;
    static char out[32];
    int n = snprintf(out, sizeof out, "%lu\n", (unsigned long)(x & 0xffff));
    _IO_SET_READ_NBYTES(ctp, n);
    SETIOV(ctp->iov, out, (size_t)n);
    return _RESMGR_NPARTS(1);
}

int main(int argc, char **argv)
{
    int prio = 10, c;
    while ((c = getopt(argc, argv, "p:")) != -1) if (c == 'p') prio = atoi(optarg);
    struct sched_param sp = { .sched_priority = prio };
    pthread_setschedparam(pthread_self(), SCHED_RR, &sp);
    dispatch_t *dpp = dispatch_create();
    static resmgr_connect_funcs_t cf;
    static resmgr_io_funcs_t io;
    static iofunc_attr_t attr;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &cf, _RESMGR_IO_NFUNCS, &io);
    io.read = io_read;
    iofunc_attr_init(&attr, S_IFCHR | 0666, NULL, NULL);
    if (dpp == NULL || resmgr_attach(dpp, NULL, "/dev/confd", _FTYPE_ANY, 0, &cf, &io, &attr) == -1) {
        perror("confd: attach /dev/confd");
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
