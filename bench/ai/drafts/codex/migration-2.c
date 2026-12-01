#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

static char contents[] = "v8\n";

static int device_open(resmgr_context_t *ctp, io_open_t *msg,
                       iofunc_attr_t *attr, void *extra)
{
    if (msg->connect.ioflag & (_IO_FLAG_WR | O_TRUNC)) {
        return EROFS;
    }

    return iofunc_open_default(ctp, msg, attr, extra);
}

static int device_read(resmgr_context_t *ctp, io_read_t *msg,
                       iofunc_ocb_t *ocb)
{
    const size_t length = sizeof(contents) - 1;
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
    if (ocb->offset >= (off_t)length || msg->i.nbytes == 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    size_t start = (size_t)ocb->offset;
    size_t count = length - start;
    if (msg->i.nbytes < count) {
        count = msg->i.nbytes;
    }

    ocb->offset += (off_t)count;
    _IO_SET_READ_NBYTES(ctp, count);
    return _RESMGR_PTR(ctp, contents + start, count);
}

static int device_write(resmgr_context_t *ctp, io_write_t *msg,
                        iofunc_ocb_t *ocb)
{
    (void)ctp;
    (void)msg;
    (void)ocb;
    return EBADF;
}

int main(void)
{
    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    resmgr_attr_t manager_attr = {0};
    resmgr_connect_funcs_t connect_funcs;
    resmgr_io_funcs_t io_funcs;
    iofunc_attr_t device_attr;

    manager_attr.nparts_max = 1;
    manager_attr.msg_max_size = 2048;

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = device_open;
    io_funcs.read = device_read;
    io_funcs.write = device_write;

    iofunc_attr_init(&device_attr, S_IFCHR | 0444, NULL, NULL);
    device_attr.nbytes = sizeof(contents) - 1;

    if (resmgr_attach(dispatch, &manager_attr, "/dev/ai-migration-2",
                      _FTYPE_ANY, 0, &connect_funcs, &io_funcs,
                      &device_attr) == -1) {
        perror("resmgr_attach");
        dispatch_destroy(dispatch);
        return EXIT_FAILURE;
    }

    dispatch_context_t *context = dispatch_context_alloc(dispatch);
    if (context == NULL) {
        perror("dispatch_context_alloc");
        dispatch_destroy(dispatch);
        return EXIT_FAILURE;
    }

    for (;;) {
        dispatch_context_t *ready = dispatch_block(context);
        if (ready == NULL) {
            if (errno == EINTR) {
                continue;
            }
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