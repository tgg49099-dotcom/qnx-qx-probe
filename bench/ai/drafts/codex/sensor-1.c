#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/iomsg.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

static const char sensor_value[] = "21500\n";

static int sensor_open(resmgr_context_t *ctp, io_open_t *msg,
                       iofunc_attr_t *attr, void *extra)
{
    if (msg->connect.ioflag & (_IO_FLAG_WR | O_TRUNC))
        return EROFS;

    return iofunc_open_default(ctp, msg, attr, extra);
}

static int sensor_read(resmgr_context_t *ctp, io_read_t *msg,
                       iofunc_ocb_t *ocb)
{
    const size_t length = sizeof(sensor_value) - 1;
    size_t count;
    size_t offset;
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

    offset = (size_t)ocb->offset;
    count = length - offset;
    if (msg->i.nbytes < count)
        count = msg->i.nbytes;

    _IO_SET_READ_NBYTES(ctp, count);
    SETIOV(ctp->iov, sensor_value + offset, count);
    ocb->offset += (off_t)count;
    return _RESMGR_NPARTS(1);
}

int main(void)
{
    dispatch_t *dispatch;
    dispatch_context_t *context;
    resmgr_attr_t resmgr_attr = {0};
    resmgr_connect_funcs_t connect_funcs;
    resmgr_io_funcs_t io_funcs;
    iofunc_attr_t device_attr;

    dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    resmgr_attr.nparts_max = 1;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = sensor_open;
    io_funcs.read = sensor_read;

    iofunc_attr_init(&device_attr,
                     S_IFCHR | S_IRUSR | S_IRGRP | S_IROTH, NULL, NULL);
    device_attr.nbytes = sizeof(sensor_value) - 1;

    if (resmgr_attach(dispatch, &resmgr_attr, "/dev/ai-sensor-1",
                      _FTYPE_ANY, 0, &connect_funcs, &io_funcs,
                      &device_attr) == -1) {
        perror("resmgr_attach");
        return EXIT_FAILURE;
    }

    context = dispatch_context_alloc(dispatch);
    if (context == NULL) {
        perror("dispatch_context_alloc");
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