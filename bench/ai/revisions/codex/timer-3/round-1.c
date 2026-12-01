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
#include <sys/stat.h>

static int flag;

static int timer_pulse(message_context_t *ctp, int code, unsigned flags,
                       void *handle)
{
    (void)ctp;
    (void)code;
    (void)flags;
    (void)handle;

    flag = 1;
    return 0;
}

static int open_flag(resmgr_context_t *ctp, io_open_t *msg,
                     RESMGR_HANDLE_T *handle, void *extra)
{
    if (msg->connect.ioflag & (_IO_FLAG_WR | O_TRUNC))
        return EACCES;

    return iofunc_open_default(ctp, msg, handle, extra);
}

static int read_flag(resmgr_context_t *ctp, io_read_t *msg, iofunc_ocb_t *ocb)
{
    static char values[2][2] = {{'0', '\n'}, {'1', '\n'}};
    size_t count;
    int status;

    status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    if (ocb->offset < 0)
        return EINVAL;

    if (ocb->offset >= (off_t)sizeof values[0] || msg->i.nbytes == 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return EOK;
    }

    count = sizeof values[0] - (size_t)ocb->offset;
    if (count > msg->i.nbytes)
        count = msg->i.nbytes;

    SETIOV(ctp->iov, values[flag] + (size_t)ocb->offset, count);
    _IO_SET_READ_NBYTES(ctp, count);
    ocb->offset += (off_t)count;
    return _RESMGR_NPARTS(1);
}

static int fail(const char *operation)
{
    perror(operation);
    return EXIT_FAILURE;
}

int main(void)
{
    static resmgr_connect_funcs_t connect_funcs;
    static resmgr_io_funcs_t io_funcs;
    static iofunc_attr_t attr;
    resmgr_attr_t resmgr_attr = {0};
    struct itimerspec timeout = {.it_value = {.tv_sec = 2}};
    struct sigevent event;
    dispatch_t *dispatch;
    dispatch_context_t *context;
    timer_t timer;
    int pulse_code;
    int coid;

    dispatch = dispatch_create();
    if (dispatch == NULL)
        return fail("dispatch_create");

    pulse_code = pulse_attach(dispatch, MSG_FLAG_ALLOC_PULSE, 0,
                              timer_pulse, NULL);
    if (pulse_code == -1)
        return fail("pulse_attach");

    coid = message_connect(dispatch, MSG_FLAG_SIDE_CHANNEL);
    if (coid == -1)
        return fail("message_connect");

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = open_flag;
    io_funcs.read = read_flag;

    iofunc_attr_init(&attr, S_IFCHR | 0444, NULL, NULL);
    attr.nbytes = 2;
    resmgr_attr.nparts_max = 1;

    if (resmgr_attach(dispatch, &resmgr_attr, "/dev/ai-timer-3",
                      _FTYPE_ANY, 0, &connect_funcs, &io_funcs, &attr) == -1)
        return fail("resmgr_attach");

    context = dispatch_context_alloc(dispatch);
    if (context == NULL)
        return fail("dispatch_context_alloc");

    SIGEV_PULSE_INIT(&event, coid, SIGEV_PULSE_PRIO_INHERIT, pulse_code, 0);
    if (timer_create(CLOCK_MONOTONIC, &event, &timer) == -1)
        return fail("timer_create");

    if (timer_settime(timer, 0, &timeout, NULL) == -1)
        return fail("timer_settime");

    for (;;) {
        dispatch_context_t *ready = dispatch_block(context);

        if (ready == NULL) {
            if (errno == EINTR)
                continue;
            return fail("dispatch_block");
        }

        context = ready;
        dispatch_handler(context);
    }
}
