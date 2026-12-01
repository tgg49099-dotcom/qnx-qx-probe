#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

static const char contents[] = "old\n";

static int device_open(resmgr_context_t *ctp, io_open_t *msg,
                       iofunc_attr_t *attr, void *extra)
{
    if (msg->connect.ioflag & (_IO_FLAG_WR | O_TRUNC))
        return EROFS;

    return iofunc_open_default(ctp, msg, attr, extra);
}

static int device_read(resmgr_context_t *ctp, io_read_t *msg,
                       iofunc_ocb_t *ocb)
{
    const off_t length = sizeof(contents) - 1;
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);

    if (status != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    if (ocb->offset < 0)
        return EINVAL;

    if (msg->i.nbytes == 0 || ocb->offset >= length) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    size_t count = (size_t)(length - ocb->offset);
    if (msg->i.nbytes < count)
        count = (size_t)msg->i.nbytes;

    SETIOV(ctp->iov, contents + ocb->offset, count);
    _IO_SET_READ_NBYTES(ctp, count);
    ocb->offset += (off_t)count;

    return _RESMGR_NPARTS(1);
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
    static iofunc_attr_t attr;
    static resmgr_connect_funcs_t connect_funcs;
    static resmgr_io_funcs_t io_funcs;
    resmgr_attr_t resmgr_attr = {0};

    dispatch_t *dpp = dispatch_create();
    if (dpp == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    resmgr_attr.nparts_max = 1;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = device_open;
    io_funcs.read = device_read;
    io_funcs.write = device_write;

    iofunc_attr_init(&attr, S_IFREG | 0444, NULL, NULL);
    attr.nbytes = sizeof(contents) - 1;

    if (resmgr_attach(dpp, &resmgr_attr, "/dev/ai-migration-1",
                      _FTYPE_ANY, 0, &connect_funcs, &io_funcs, &attr) == -1) {
        perror("resmgr_attach");
        dispatch_destroy(dpp);
        return EXIT_FAILURE;
    }

    dispatch_context_t *ctp = dispatch_context_alloc(dpp);
    if (ctp == NULL) {
        perror("dispatch_context_alloc");
        dispatch_destroy(dpp);
        return EXIT_FAILURE;
    }

    for (;;) {
        dispatch_context_t *ready = dispatch_block(ctp);
        if (ready == NULL) {
            if (errno == EINTR)
                continue;

            perror("dispatch_block");
            break;
        }

        ctp = ready;
        dispatch_handler(ctp);
    }

    dispatch_context_free(ctp);
    dispatch_destroy(dpp);
    return EXIT_FAILURE;
}