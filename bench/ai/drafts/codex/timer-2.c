#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/neutrino.h>
#include <sys/resmgr.h>
#include <sys/stat.h>
#include <time.h>

#define DEVICE_PATH "/dev/ai-timer-2"

enum {
    FLAG_SIZE = 2,
    TIMER_PULSE_CODE = _PULSE_CODE_MINAVAIL
};

static iofunc_attr_t device_attr;
static resmgr_connect_funcs_t connect_funcs;
static resmgr_io_funcs_t io_funcs;

/* The dispatch loop serializes pulse and I/O handlers. */
static unsigned flag;
static const char flag_text[2][FLAG_SIZE] = {
    {'0', '\n'},
    {'1', '\n'}
};

static int open_device(resmgr_context_t *ctp, io_open_t *msg,
                       iofunc_attr_t *attr, void *extra)
{
    if (msg->connect.ioflag & (_IO_FLAG_WR | O_TRUNC)) {
        return EROFS;
    }

    return iofunc_open_default(ctp, msg, attr, extra);
}

static int read_device(resmgr_context_t *ctp, io_read_t *msg,
                       iofunc_ocb_t *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK) {
        return status;
    }

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) {
        return ENOSYS;
    }

    if (ocb->offset < 0) {
        return EINVAL;
    }

    if (ocb->offset >= FLAG_SIZE || msg->i.nbytes == 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    size_t offset = (size_t)ocb->offset;
    size_t count = FLAG_SIZE - offset;
    if (msg->i.nbytes < count) {
        count = msg->i.nbytes;
    }

    SETIOV(ctp->iov, flag_text[flag] + offset, count);
    _IO_SET_READ_NBYTES(ctp, count);
    ocb->offset += count;

    return _RESMGR_NPARTS(1);
}

static int timer_pulse(message_context_t *ctp, int code, unsigned flags,
                       void *handle)
{
    (void)ctp;
    (void)code;
    (void)flags;
    (void)handle;

    flag ^= 1U;
    return EOK;
}

int main(void)
{
    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    resmgr_attr_t resmgr_attr = {
        .nparts_max = 1,
        .msg_max_size = 2048
    };

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = open_device;
    io_funcs.read = read_device;

    iofunc_attr_init(&device_attr, S_IFCHR | 0444, NULL, NULL);
    device_attr.nbytes = FLAG_SIZE;

    if (resmgr_attach(dispatch, &resmgr_attr, DEVICE_PATH, _FTYPE_ANY, 0,
                      &connect_funcs, &io_funcs, &device_attr) == -1) {
        perror("resmgr_attach " DEVICE_PATH);
        return EXIT_FAILURE;
    }

    int pulse_code = pulse_attach(dispatch, 0, TIMER_PULSE_CODE,
                                  timer_pulse, NULL);
    if (pulse_code == -1) {
        perror("pulse_attach");
        return EXIT_FAILURE;
    }

    int coid = message_connect(dispatch, MSG_FLAG_SIDE_CHANNEL);
    if (coid == -1) {
        perror("message_connect");
        return EXIT_FAILURE;
    }

    dispatch_context_t *context = dispatch_context_alloc(dispatch);
    if (context == NULL) {
        perror("dispatch_context_alloc");
        return EXIT_FAILURE;
    }

    struct sigevent event;
    SIGEV_PULSE_INIT(&event, coid, SIGEV_PULSE_PRIO_INHERIT, pulse_code, 0);

    timer_t timer;
    if (timer_create(CLOCK_MONOTONIC, &event, &timer) == -1) {
        perror("timer_create");
        return EXIT_FAILURE;
    }

    const struct itimerspec interval = {
        .it_value = { .tv_sec = 1 },
        .it_interval = { .tv_sec = 1 }
    };

    if (timer_settime(timer, 0, &interval, NULL) == -1) {
        perror("timer_settime");
        return EXIT_FAILURE;
    }

    for (;;) {
        dispatch_context_t *ready = dispatch_block(context);
        if (ready == NULL) {
            if (errno == EINTR) {
                continue;
            }

            perror("dispatch_block");
            return EXIT_FAILURE;
        }

        context = ready;
        dispatch_handler(context);
    }
}