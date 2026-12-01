#include <sys/neutrino.h>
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
#include <sys/stat.h>
#include <time.h>

#define DEVICE_PATH "/dev/ai-interrupt-1"

typedef struct {
    iofunc_ocb_t base;
    char snapshot[sizeof("18446744073709551615\n")];
    size_t snapshot_length;
} counter_ocb_t;

/* The dispatch loop serializes pulse handling and device reads. */
static uint64_t sample_count;

static iofunc_ocb_t *allocate_ocb(resmgr_context_t *ctp, iofunc_attr_t *attr)
{
    counter_ocb_t *ocb;

    (void)ctp;
    (void)attr;

    ocb = calloc(1, sizeof(*ocb));
    return ocb == NULL ? NULL : &ocb->base;
}

static void free_ocb(iofunc_ocb_t *ocb)
{
    free(ocb);
}

static int counter_open(resmgr_context_t *ctp, io_open_t *msg,
                        RESMGR_HANDLE_T *handle, void *extra)
{
    if ((msg->connect.ioflag & (_IO_FLAG_WR | O_TRUNC)) != 0) {
        return EROFS;
    }

    return iofunc_open_default(ctp, msg, handle, extra);
}

static int counter_read(resmgr_context_t *ctp, io_read_t *msg,
                        iofunc_ocb_t *base)
{
    counter_ocb_t *ocb = (counter_ocb_t *)base;
    size_t count;
    size_t offset;
    int status;

    status = iofunc_read_verify(ctp, msg, base, NULL);
    if (status != EOK) {
        return status;
    }
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) {
        return ENOSYS;
    }
    if (base->offset < 0) {
        return EINVAL;
    }
    if (msg->i.nbytes == 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    /* Keep partial reads consistent while the live counter advances. */
    if (ocb->snapshot_length == 0) {
        int length = snprintf(ocb->snapshot, sizeof(ocb->snapshot),
                              "%" PRIu64 "\n", sample_count);
        if (length < 0 || (size_t)length >= sizeof(ocb->snapshot)) {
            return EIO;
        }
        ocb->snapshot_length = (size_t)length;
    }

    if ((uintmax_t)base->offset >= ocb->snapshot_length) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    offset = (size_t)base->offset;
    count = ocb->snapshot_length - offset;
    if (count > msg->i.nbytes) {
        count = msg->i.nbytes;
    }

    SETIOV(ctp->iov, ocb->snapshot + offset, count);
    base->offset += count;
    _IO_SET_READ_NBYTES(ctp, count);
    return _RESMGR_NPARTS(1);
}

static int sample_pulse(message_context_t *ctp, int code, unsigned flags,
                        void *handle)
{
    (void)ctp;
    (void)code;
    (void)flags;
    (void)handle;

    ++sample_count;
    return 0;
}

int main(void)
{
    static iofunc_funcs_t ocb_funcs = {
        _IOFUNC_NFUNCS, allocate_ocb, free_ocb
    };
    static iofunc_mount_t mount;
    static iofunc_attr_t attr;
    static resmgr_connect_funcs_t connect_funcs;
    static resmgr_io_funcs_t io_funcs;
    resmgr_attr_t resmgr_attr = {0};
    struct sigevent event;
    const struct itimerspec interval = {
        .it_value = {0, 100000000L},
        .it_interval = {0, 100000000L}
    };
    dispatch_t *dispatch;
    dispatch_context_t *context;
    timer_t timer;
    int channel;
    int connection;
    int pulse_code;

    channel = ChannelCreate(0);
    if (channel == -1) {
        perror("ChannelCreate");
        return EXIT_FAILURE;
    }
    dispatch = dispatch_create_channel(channel, 0);
    if (dispatch == NULL) {
        perror("dispatch_create_channel");
        return EXIT_FAILURE;
    }

    resmgr_attr.nparts_max = 1;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = counter_open;
    io_funcs.read = counter_read;

    iofunc_attr_init(&attr, S_IFCHR | 0444, NULL, NULL);
    if (iofunc_mount_init(&mount, sizeof(mount)) != EOK)
        return EXIT_FAILURE;
    mount.funcs = &ocb_funcs;
    attr.mount = &mount;

    if (resmgr_attach(dispatch, &resmgr_attr, DEVICE_PATH, _FTYPE_ANY, 0,
                      &connect_funcs, &io_funcs, &attr) == -1) {
        perror("resmgr_attach");
        return EXIT_FAILURE;
    }

    pulse_code = pulse_attach(dispatch, MSG_FLAG_ALLOC_PULSE, 0,
                              sample_pulse, NULL);
    if (pulse_code == -1) {
        perror("pulse_attach");
        return EXIT_FAILURE;
    }

    context = dispatch_context_alloc(dispatch);
    if (context == NULL) {
        perror("dispatch_context_alloc");
        return EXIT_FAILURE;
    }

    connection = ConnectAttach(0, 0, channel, _NTO_SIDE_CHANNEL, 0);
    if (connection == -1) {
        perror("ConnectAttach");
        return EXIT_FAILURE;
    }

    /* A periodic software timer queues pulses on this process's channel. */
    SIGEV_PULSE_INIT(&event, connection, -1, pulse_code, 0);
    if (timer_create(CLOCK_MONOTONIC, &event, &timer) == -1) {
        perror("timer_create");
        return EXIT_FAILURE;
    }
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
