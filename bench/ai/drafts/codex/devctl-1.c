#include <sys/types.h>
#include <sys/stat.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <devctl.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEVICE_PATH "/dev/ai-devctl-1"
#define DCMD_AI_GET_COUNTER __DIOF(_DCMD_MISC, 0x80, int)

static const int counter = 0;
static const char counter_text[] = "0\n";
static iofunc_attr_t device_attr;

static int device_open(resmgr_context_t *ctp, io_open_t *msg,
                       iofunc_attr_t *attr, void *extra)
{
    if (msg->connect.ioflag & (_IO_FLAG_WR | O_TRUNC))
        return EACCES;

    return iofunc_open_default(ctp, msg, attr, extra);
}

static int device_read(resmgr_context_t *ctp, io_read_t *msg,
                       iofunc_ocb_t *ocb)
{
    const size_t length = sizeof(counter_text) - 1;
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
        return _RESMGR_NPARTS(0);
    }

    count = length - (size_t)ocb->offset;
    if (msg->i.nbytes < count)
        count = msg->i.nbytes;

    SETIOV(ctp->iov, counter_text + (size_t)ocb->offset, count);
    _IO_SET_READ_NBYTES(ctp, count);
    ocb->offset += (off_t)count;
    ocb->attr->flags |= IOFUNC_ATTR_ATIME;

    return _RESMGR_NPARTS(1);
}

static int device_devctl(resmgr_context_t *ctp, io_devctl_t *msg,
                         iofunc_ocb_t *ocb)
{
    if (msg->i.dcmd != DCMD_AI_GET_COUNTER)
        return iofunc_devctl_default(ctp, msg, ocb);

    if (!(ocb->ioflag & _IO_FLAG_RD))
        return EBADF;

    if (msg->i.nbytes < sizeof(counter))
        return EINVAL;

    memset(&msg->o, 0, sizeof(msg->o));
    msg->o.nbytes = sizeof(counter);
    memcpy(_DEVCTL_DATA(msg->o), &counter, sizeof(counter));

    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o) + sizeof(counter));
}

int main(void)
{
    dispatch_t *dispatch;
    dispatch_context_t *context;
    resmgr_attr_t resmgr_attr = {0};
    resmgr_connect_funcs_t connect_funcs;
    resmgr_io_funcs_t io_funcs;

    dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    resmgr_attr.nparts_max = 1;
    resmgr_attr.msg_max_size = 2048;

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = device_open;
    io_funcs.read = device_read;
    io_funcs.devctl = device_devctl;

    iofunc_attr_init(&device_attr, S_IFCHR | 0444, NULL, NULL);
    device_attr.nbytes = sizeof(counter_text) - 1;

    if (resmgr_attach(dispatch, &resmgr_attr, DEVICE_PATH, _FTYPE_ANY, 0,
                      &connect_funcs, &io_funcs, &device_attr) == -1) {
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