#define _QNX_SOURCE 1

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/neutrino.h>
#include <sys/resmgr.h>

static iofunc_attr_t device_attr;
static int latch;
static char latch_text[2][2] = {{'0', '\n'}, {'1', '\n'}};

static int open_latch(resmgr_context_t *ctp, io_open_t *msg,
                      RESMGR_HANDLE_T *handle, void *extra)
{
    unsigned int flags = msg->connect.ioflag;

    if ((flags & (_IO_FLAG_RD | _IO_FLAG_WR)) != _IO_FLAG_RD ||
        (flags & O_TRUNC) != 0) {
        return EACCES;
    }

    return iofunc_open_default(ctp, msg, handle, extra);
}

static int read_latch(resmgr_context_t *ctp, io_read_t *msg,
                      iofunc_ocb_t *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK) {
        return status;
    }

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE ||
        ocb->offset < 0) {
        return EINVAL;
    }

    if (ocb->offset >= 2 || msg->i.nbytes == 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    size_t offset = (size_t)ocb->offset;
    size_t count = sizeof(latch_text[0]) - offset;
    if (msg->i.nbytes < count) {
        count = msg->i.nbytes;
    }

    SETIOV(ctp->iov, latch_text[latch] + offset, count);
    _IO_SET_READ_NBYTES(ctp, count);
    ocb->offset += count;
    ocb->attr->flags |= IOFUNC_ATTR_ATIME;
    return _RESMGR_NPARTS(1);
}

static int set_latch(message_context_t *ctp, int code,
                     unsigned int flags, void *handle)
{
    (void)ctp;
    (void)code;
    (void)flags;
    (void)handle;

    latch = 1;
    return 0;
}

static void fail(const char *operation)
{
    perror(operation);
    exit(EXIT_FAILURE);
}

int main(void)
{
    static resmgr_connect_funcs_t connect_funcs;
    static resmgr_io_funcs_t io_funcs;
    resmgr_attr_t resmgr_attr = {0};

    dispatch_t *dpp = dispatch_create();
    if (dpp == NULL) {
        fail("dispatch_create");
    }

    resmgr_attr.nparts_max = 1;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = open_latch;
    io_funcs.read = read_latch;

    iofunc_attr_init(&device_attr, S_IFCHR | 0444, NULL, NULL);
    device_attr.nbytes = sizeof(latch_text[0]);

    if (resmgr_attach(dpp, &resmgr_attr, "/dev/ai-interrupt-2",
                      _FTYPE_ANY, 0, &connect_funcs, &io_funcs,
                      &device_attr) == -1) {
        fail("resmgr_attach");
    }

    int pulse_code = pulse_attach(dpp, MSG_FLAG_ALLOC_PULSE, 0,
                                  set_latch, NULL);
    if (pulse_code == -1) {
        fail("pulse_attach");
    }

    int coid = message_connect(dpp, MSG_FLAG_SIDE_CHANNEL);
    if (coid == -1) {
        fail("message_connect");
    }

    dispatch_context_t *ctp = dispatch_context_alloc(dpp);
    if (ctp == NULL) {
        fail("dispatch_context_alloc");
    }

    /* A one-shot timer delivers the simulated interrupt after three seconds. */
    struct sigevent event;
    SIGEV_PULSE_INIT(&event, coid, SIGEV_PULSE_PRIO_INHERIT, pulse_code, 0);

    timer_t timer;
    if (timer_create(CLOCK_MONOTONIC, &event, &timer) == -1) {
        fail("timer_create");
    }

    const struct itimerspec delay = {.it_value = {.tv_sec = 3}};
    if (timer_settime(timer, 0, &delay, NULL) == -1) {
        fail("timer_settime");
    }

    /* Both the pulse and the resource manager requests run on this thread. */
    for (;;) {
        dispatch_context_t *ready = dispatch_block(ctp);
        if (ready == NULL) {
            if (errno == EINTR) {
                continue;
            }
            fail("dispatch_block");
        }

        ctp = ready;
        dispatch_handler(ctp);
    }
}
