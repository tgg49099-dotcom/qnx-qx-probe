#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define DEVICE_PATH "/dev/ai-migration-3"

struct counter_ocb {
    iofunc_ocb_t base;
    char text[32];
    size_t length;
};

/* The foreground dispatch loop serializes pulses and client requests. */
static uint64_t event_count;

static int on_pulse(message_context_t *ctp, int code, unsigned flags,
                    void *handle)
{
    (void)ctp;
    (void)code;
    (void)flags;
    (void)handle;

    if (event_count < UINT64_MAX)
        ++event_count;

    return 0;
}

/* Snapshot the count at open so partial reads see one consistent value. */
static iofunc_ocb_t *allocate_ocb(resmgr_context_t *ctp, iofunc_attr_t *attr)
{
    struct counter_ocb *ocb;

    (void)ctp;
    (void)attr;

    ocb = calloc(1, sizeof(*ocb));
    if (ocb == NULL)
        return NULL;

    ocb->length = (size_t)snprintf(ocb->text, sizeof(ocb->text),
                                   "%" PRIu64 "\n", event_count);
    return &ocb->base;
}

static void free_ocb(iofunc_ocb_t *ocb)
{
    free(ocb);
}

static int counter_open(resmgr_context_t *ctp, io_open_t *msg,
                        iofunc_attr_t *attr, void *extra)
{
    if (msg->connect.ioflag & (_IO_FLAG_WR | O_TRUNC))
        return EROFS;

    return iofunc_open_default(ctp, msg, attr, extra);
}

static int counter_read(resmgr_context_t *ctp, io_read_t *msg,
                        iofunc_ocb_t *base)
{
    struct counter_ocb *ocb = (struct counter_ocb *)base;
    size_t offset;
    size_t bytes;
    int status;

    status = iofunc_read_verify(ctp, msg, base, NULL);
    if (status != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    if (base->offset < 0)
        return EINVAL;

    if ((uintmax_t)base->offset >= ocb->length || msg->i.nbytes == 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    offset = (size_t)base->offset;
    bytes = ocb->length - offset;
    if (bytes > msg->i.nbytes)
        bytes = msg->i.nbytes;

    base->offset += bytes;
    _IO_SET_READ_NBYTES(ctp, bytes);
    return _RESMGR_PTR(ctp, ocb->text + offset, bytes);
}

int main(void)
{
    static resmgr_connect_funcs_t connect_funcs;
    static resmgr_io_funcs_t io_funcs;
    static iofunc_attr_t attr;
    static iofunc_funcs_t ocb_funcs = {
        .nfuncs = _IOFUNC_NFUNCS,
        .ocb_calloc = allocate_ocb,
        .ocb_free = free_ocb
    };
    static iofunc_mount_t mount = {
        .funcs = &ocb_funcs
    };
    resmgr_attr_t resmgr_attr = {
        .nparts_max = 1,
        .msg_max_size = 2048
    };
    const struct itimerspec interval = {
        .it_value = { .tv_sec = 1 },
        .it_interval = { .tv_sec = 1 }
    };
    dispatch_t *dpp;
    dispatch_context_t *ctp;
    dispatch_context_t *ready;
    struct sigevent event;
    timer_t timer;
    int pulse_code;
    int coid;
    const char *failed_operation;

    dpp = dispatch_create();
    if (dpp == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    failed_operation = "pulse_attach";
    pulse_code = pulse_attach(dpp, MSG_FLAG_ALLOC_PULSE, 0, on_pulse, NULL);
    if (pulse_code == -1)
        goto fail_dispatch;

    failed_operation = "message_connect";
    coid = message_connect(dpp, MSG_FLAG_SIDE_CHANNEL);
    if (coid == -1)
        goto fail_dispatch;

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = counter_open;
    io_funcs.read = counter_read;

    iofunc_attr_init(&attr, S_IFCHR | 0444, NULL, NULL);
    attr.mount = &mount;

    failed_operation = "resmgr_attach";
    if (resmgr_attach(dpp, &resmgr_attr, DEVICE_PATH, _FTYPE_ANY, 0,
                      &connect_funcs, &io_funcs, &attr) == -1)
        goto fail_dispatch;

    failed_operation = "dispatch_context_alloc";
    ctp = dispatch_context_alloc(dpp);
    if (ctp == NULL)
        goto fail_dispatch;

    SIGEV_PULSE_INIT(&event, coid, SIGEV_PULSE_PRIO_INHERIT, pulse_code, 0);
    failed_operation = "timer_create";
    if (timer_create(CLOCK_MONOTONIC, &event, &timer) == -1)
        goto fail_context;

    if (timer_settime(timer, 0, &interval, NULL) == -1) {
        failed_operation = "timer_settime";
    } else {
        failed_operation = "dispatch_block";
        for (;;) {
            ready = dispatch_block(ctp);
            if (ready != NULL) {
                ctp = ready;
                dispatch_handler(ctp);
            } else if (errno != EINTR) {
                break;
            }
        }
    }

    perror(failed_operation);
    timer_delete(timer);
    dispatch_context_free(ctp);
    dispatch_destroy(dpp);
    return EXIT_FAILURE;

fail_context:
    perror(failed_operation);
    dispatch_context_free(ctp);
    dispatch_destroy(dpp);
    return EXIT_FAILURE;

fail_dispatch:
    perror(failed_operation);
    dispatch_destroy(dpp);
    return EXIT_FAILURE;
}