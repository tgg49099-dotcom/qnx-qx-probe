#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <signal.h>
#include <sys/neutrino.h>
#include <time.h>

enum { sample_pulse = _PULSE_CODE_MINAVAIL };
static iofunc_attr_t attribute;
static char sample[32];
static int current;

static int on_sample(message_context_t *ctp, int code, unsigned flags, void *arg)
{
    (void)ctp;
    (void)code;
    (void)flags;
    (void)arg;
    ++current;
    return 0;
}

static int read_node(resmgr_context_t *ctp, io_read_t *msg, iofunc_ocb_t *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    int length = snprintf(sample, sizeof(sample), "%d\n", current);
    const char *data = sample;
    size_t count = 0;
    if (ocb->offset >= 0 && ocb->offset < length) {
        size_t remaining = length - ocb->offset;
        count = msg->i.nbytes < remaining ? msg->i.nbytes : remaining;
    }
    _IO_SET_READ_NBYTES(ctp, count);
    if (!count)
        return _RESMGR_NPARTS(0);
    const char *start = data + ocb->offset;
    ocb->offset += count;
    return _RESMGR_PTR(ctp, start, count);
}

int main(void)
{
    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL)
        return EXIT_FAILURE;
    resmgr_connect_funcs_t connect;
    resmgr_io_funcs_t io;
    resmgr_attr_t resources = {.nparts_max = 1, .msg_max_size = 2048};
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect, _RESMGR_IO_NFUNCS, &io);
    io.read = read_node;


    iofunc_attr_init(&attribute, S_IFCHR | 0444, NULL, NULL);
    attribute.nbytes = 2;
    if (resmgr_attach(dispatch, &resources, "/dev/ai-timer-1", _FTYPE_ANY, 0,
                      &connect, &io, &attribute) == -1)
        return EXIT_FAILURE;
    if (pulse_attach(dispatch, 0, sample_pulse, on_sample, NULL) == -1)
        return EXIT_FAILURE;
    int connection = message_connect(dispatch, MSG_FLAG_SIDE_CHANNEL);
    if (connection == -1)
        return EXIT_FAILURE;
    struct sigevent event;
    SIGEV_PULSE_INIT(&event, connection, SIGEV_PULSE_PRIO_INHERIT, sample_pulse, 0);
    timer_t timer;
    if (timer_create(CLOCK_MONOTONIC, &event, &timer) == -1)
        return EXIT_FAILURE;
    struct itimerspec schedule = {.it_interval = {0, 100000000}, .it_value = {0, 100000000}};
    if (timer_settime(timer, 0, &schedule, NULL) == -1)
        return EXIT_FAILURE;
    dispatch_context_t *ctx = dispatch_context_alloc(dispatch);
    if (ctx == NULL)
        return EXIT_FAILURE;
    for (;;) {
        dispatch_context_t *next = dispatch_block(ctx);
        if (next == NULL) {
            if (errno == EINTR)
                continue;
            return EXIT_FAILURE;
        }
        ctx = next;
        dispatch_handler(ctx);
    }
}
