struct counter_ocb;
#define IOFUNC_OCB_T struct counter_ocb

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/neutrino.h>
#include <sys/resmgr.h>
#include <time.h>

struct counter_ocb {
    iofunc_ocb_t base;
    char snapshot[sizeof("18446744073709551615\n")];
    size_t length;
};

struct producer_config {
    int connection;
    int pulse_code;
};

/* The dispatch thread owns the count and takes a snapshot for each open. */
static uint64_t completion_count;

static struct counter_ocb *allocate_ocb(resmgr_context_t *ctp,
                                        iofunc_attr_t *attr)
{
    struct counter_ocb *ocb = calloc(1, sizeof(*ocb));

    (void)ctp;
    (void)attr;

    if (ocb != NULL) {
        ocb->length = (size_t)snprintf(ocb->snapshot, sizeof(ocb->snapshot),
                                       "%" PRIu64 "\n", completion_count);
    }

    return ocb;
}

static void free_ocb(struct counter_ocb *ocb)
{
    free(ocb);
}

static int counter_open(resmgr_context_t *ctp, io_open_t *msg,
                        iofunc_attr_t *attr, void *extra)
{
    if (msg->connect.ioflag & (_IO_FLAG_WR | O_TRUNC))
        return EACCES;

    return iofunc_open_default(ctp, msg, attr, extra);
}

static int counter_read(resmgr_context_t *ctp, io_read_t *msg,
                        struct counter_ocb *ocb)
{
    int status = iofunc_read_verify(ctp, msg, &ocb->base, NULL);

    if (status != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    if (ocb->base.offset < 0)
        return EINVAL;

#ifdef _IO_READ_GET_NBYTES
    uint64_t requested = _IO_READ_GET_NBYTES(msg);
#else
    uint64_t requested = msg->i.nbytes;
#endif

    if (requested == 0 || (uint64_t)ocb->base.offset >= ocb->length) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    size_t offset = (size_t)ocb->base.offset;
    size_t count = ocb->length - offset;

    if (requested < count)
        count = (size_t)requested;

    ocb->base.offset += (off_t)count;
    _IO_SET_READ_NBYTES(ctp, count);
    SETIOV(ctp->iov, ocb->snapshot + offset, count);
    return _RESMGR_NPARTS(1);
}

static int handle_completion(message_context_t *ctp, int code,
                             unsigned flags, void *handle)
{
    (void)ctp;
    (void)code;
    (void)flags;
    (void)handle;

    ++completion_count;
    return 0;
}

static void sleep_for(struct timespec delay)
{
    while (nanosleep(&delay, &delay) == -1) {
        if (errno != EINTR) {
            perror("nanosleep");
            exit(EXIT_FAILURE);
        }
    }
}

static void *produce_completions(void *arg)
{
    const struct producer_config *config = arg;
    const struct timespec interval = { .tv_sec = 1 };
    const struct timespec retry_delay = { .tv_nsec = 10000000L };

    for (;;) {
        sleep_for(interval);

        while (MsgSendPulse(config->connection, -1,
                            config->pulse_code, 0) == -1) {
            if (errno != EAGAIN && errno != EINTR) {
                perror("MsgSendPulse");
                exit(EXIT_FAILURE);
            }

            sleep_for(retry_delay);
        }
    }

    return NULL;
}

int main(void)
{
    static iofunc_funcs_t ocb_funcs = {
        _IOFUNC_NFUNCS, allocate_ocb, free_ocb
    };
    static iofunc_mount_t mount = { .funcs = &ocb_funcs };
    static iofunc_attr_t device_attr;
    static resmgr_connect_funcs_t connect_funcs;
    static resmgr_io_funcs_t io_funcs;
    static struct producer_config config;

    resmgr_attr_t resmgr_attr = { .nparts_max = 1 };
    dispatch_t *dispatch = dispatch_create();
    pthread_t producer;

    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = counter_open;
    io_funcs.read = counter_read;

    iofunc_attr_init(&device_attr, S_IFCHR | 0444, NULL, NULL);
    device_attr.mount = &mount;

    if (resmgr_attach(dispatch, &resmgr_attr, "/dev/ai-interrupt-3",
                      _FTYPE_ANY, 0, &connect_funcs, &io_funcs,
                      &device_attr) == -1) {
        perror("resmgr_attach");
        return EXIT_FAILURE;
    }

    config.pulse_code = pulse_attach(dispatch, MSG_FLAG_ALLOC_PULSE, 0,
                                     handle_completion, NULL);
    if (config.pulse_code == -1) {
        perror("pulse_attach");
        return EXIT_FAILURE;
    }

    config.connection = message_connect(dispatch, MSG_FLAG_SIDE_CHANNEL);
    if (config.connection == -1) {
        perror("message_connect");
        return EXIT_FAILURE;
    }

    dispatch_context_t *context = dispatch_context_alloc(dispatch);
    if (context == NULL) {
        perror("dispatch_context_alloc");
        return EXIT_FAILURE;
    }

    int status = pthread_create(&producer, NULL, produce_completions, &config);
    if (status != EOK) {
        fprintf(stderr, "pthread_create: %s\n", strerror(status));
        return EXIT_FAILURE;
    }

    for (;;) {
        dispatch_context_t *ready = dispatch_block(context);

        if (ready == NULL) {
            if (errno == EINTR)
                continue;
            perror("dispatch_block");
            return EXIT_FAILURE;
        }

        context = ready;
        dispatch_handler(context);
    }
}