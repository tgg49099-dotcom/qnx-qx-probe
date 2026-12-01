#include <devctl.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/iomsg.h>
#include <sys/resmgr.h>

#define DEVICE_PATH "/dev/ai-devctl-3"
#define DCMD_EXCHANGE_STATE __DIOTF(_DCMD_MISC, 0x80, int)

static const char meter_text[] = "1\n";
static int state = 1;

static int meter_open(resmgr_context_t *ctp, io_open_t *msg,
                      RESMGR_HANDLE_T *handle, void *extra)
{
    if ((msg->connect.ioflag & (_IO_FLAG_RD | _IO_FLAG_WR)) != _IO_FLAG_RD)
        return EACCES;

    return iofunc_open_default(ctp, msg, handle, extra);
}

static int meter_read(resmgr_context_t *ctp, io_read_t *msg,
                      iofunc_ocb_t *ocb)
{
    const size_t length = sizeof(meter_text) - 1;
    size_t count;
    int status;

    status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    if (ocb->offset < 0)
        return EINVAL;

    if (ocb->offset >= (off_t)length || msg->i.nbytes == 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return EOK;
    }

    count = length - (size_t)ocb->offset;
    if (count > msg->i.nbytes)
        count = msg->i.nbytes;

    _IO_SET_READ_NBYTES(ctp, count);
    SETIOV(ctp->iov, meter_text + ocb->offset, count);
    ocb->offset += (off_t)count;
    return _RESMGR_NPARTS(1);
}

static int meter_devctl(resmgr_context_t *ctp, io_devctl_t *msg,
                        iofunc_ocb_t *ocb)
{
    int incoming;
    int previous;
    int received;

    if (msg->i.dcmd != DCMD_EXCHANGE_STATE)
        return ENOSYS;

    if ((ocb->ioflag & (_IO_FLAG_RD | _IO_FLAG_WR)) != _IO_FLAG_RD)
        return EBADF;

    if (msg->i.nbytes != sizeof(incoming))
        return EINVAL;

    received = resmgr_msgread(ctp, &incoming, sizeof(incoming),
                              sizeof(msg->i));
    if (received == -1)
        return errno;
    if (received != (int)sizeof(incoming))
        return EINVAL;

    previous = state;
    state = incoming;

    memset(&msg->o, 0, sizeof(msg->o));
    msg->o.nbytes = sizeof(previous);
    memcpy(_DEVCTL_DATA(msg->o), &previous, sizeof(previous));
    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o) + sizeof(previous));
}

int main(void)
{
    dispatch_t *dispatch;
    dispatch_context_t *context;
    resmgr_attr_t resource = {0};
    resmgr_connect_funcs_t connect_funcs;
    resmgr_io_funcs_t io_funcs;
    iofunc_attr_t attr;

    dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    resource.nparts_max = 1;
    resource.msg_max_size = 2048;

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = meter_open;
    io_funcs.read = meter_read;
    io_funcs.devctl = meter_devctl;

    iofunc_attr_init(&attr, S_IFCHR | 0444, NULL, NULL);
    attr.nbytes = sizeof(meter_text) - 1;

    if (resmgr_attach(dispatch, &resource, DEVICE_PATH, _FTYPE_ANY, 0,
                      &connect_funcs, &io_funcs, &attr) == -1) {
        perror("resmgr_attach");
        dispatch_destroy(dispatch);
        return EXIT_FAILURE;
    }

    context = dispatch_context_alloc(dispatch);
    if (context == NULL) {
        perror("dispatch_context_alloc");
        dispatch_destroy(dispatch);
        return EXIT_FAILURE;
    }

    for (;;) {
        dispatch_context_t *ready = dispatch_block(context);

        if (ready == NULL) {
            if (errno == EINTR)
                continue;
            perror("dispatch_block");
            break;
        }

        context = ready;
        dispatch_handler(context);
    }

    dispatch_context_free(context);
    dispatch_destroy(dispatch);
    return EXIT_FAILURE;
}
