#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

enum { REGISTER_CAPACITY = 1 };

static unsigned char mode_register[REGISTER_CAPACITY] = { 'A' };

static int register_read(resmgr_context_t *ctp, io_read_t *msg,
                         iofunc_ocb_t *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;
    if (ocb->offset < 0)
        return EINVAL;

    if (msg->i.nbytes == 0 || ocb->offset >= REGISTER_CAPACITY) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    SETIOV(ctp->iov, mode_register + ocb->offset, 1);
    _IO_SET_READ_NBYTES(ctp, 1);
    ++ocb->offset;
    ocb->attr->flags |= IOFUNC_ATTR_ATIME;
    return _RESMGR_NPARTS(1);
}

static int register_write(resmgr_context_t *ctp, io_write_t *msg,
                          iofunc_ocb_t *ocb)
{
    int status = iofunc_write_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    if (msg->i.nbytes == 0) {
        _IO_SET_WRITE_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    off_t offset = (ocb->ioflag & O_APPEND) ? ocb->attr->nbytes : ocb->offset;
    if (offset < 0)
        return EINVAL;
    if (offset >= REGISTER_CAPACITY)
        return ENOSPC;

    unsigned char value;
    int received = resmgr_msgread(ctp, &value, sizeof(value), sizeof(msg->i));
    if (received == -1)
        return errno;
    if (received != sizeof(value))
        return EIO;

    mode_register[offset] = value;
    ocb->offset = offset + 1;
    ocb->attr->flags |= IOFUNC_ATTR_MTIME | IOFUNC_ATTR_CTIME;
    _IO_SET_WRITE_NBYTES(ctp, 1);
    return _RESMGR_NPARTS(0);
}

int main(void)
{
    static const char path[] = "/dev/ai-register-2";
    resmgr_attr_t resmgr_attr = { 0 };
    resmgr_connect_funcs_t connect_funcs;
    resmgr_io_funcs_t io_funcs;
    iofunc_attr_t attr;

    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    resmgr_attr.nparts_max = 1;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    io_funcs.read = register_read;
    io_funcs.write = register_write;
    iofunc_attr_init(&attr, S_IFCHR | 0666, NULL, NULL);
    attr.nbytes = REGISTER_CAPACITY;

    if (resmgr_attach(dispatch, &resmgr_attr, path, _FTYPE_ANY, 0,
                      &connect_funcs, &io_funcs, &attr) == -1) {
        perror(path);
        return EXIT_FAILURE;
    }

    dispatch_context_t *context = dispatch_context_alloc(dispatch);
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
