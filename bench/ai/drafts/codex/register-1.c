#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

enum { REGISTER_CAPACITY = 2 };

static char register_bytes[REGISTER_CAPACITY] = { '0', '0' };
static iofunc_attr_t register_attr;
static resmgr_connect_funcs_t connect_funcs;
static resmgr_io_funcs_t io_funcs;

static int register_open(resmgr_context_t *ctp, io_open_t *msg,
                         iofunc_attr_t *attr, void *extra)
{
    int status = iofunc_open_default(ctp, msg, attr, extra);

    /* Opening with O_TRUNC leaves the register's contents and size intact. */
    attr->nbytes = REGISTER_CAPACITY;
    return status;
}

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

    if (ocb->offset >= REGISTER_CAPACITY || msg->i.nbytes == 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    size_t offset = (size_t)ocb->offset;
    size_t available = REGISTER_CAPACITY - offset;
    size_t requested = msg->i.nbytes;
    size_t count = requested < available ? requested : available;

    ocb->offset += count;
    ocb->attr->flags |= IOFUNC_ATTR_ATIME;
    _IO_SET_READ_NBYTES(ctp, count);
    return _RESMGR_PTR(ctp, register_bytes + offset, count);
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

    off_t position = ocb->offset;
    if (ocb->ioflag & O_APPEND)
        position = REGISTER_CAPACITY;
    if (position < 0)
        return EINVAL;
    if (position >= REGISTER_CAPACITY)
        return ENOSPC;

    size_t offset = (size_t)position;
    size_t available = REGISTER_CAPACITY - offset;
    size_t requested = msg->i.nbytes;
    size_t count = requested < available ? requested : available;

    char incoming[REGISTER_CAPACITY];
    int received = resmgr_msgread(ctp, incoming, count, sizeof(msg->i));
    if (received == -1)
        return errno;
    if ((size_t)received != count)
        return EIO;

    memcpy(register_bytes + offset, incoming, count);
    ocb->offset = position + count;
    ocb->attr->flags |= IOFUNC_ATTR_MTIME | IOFUNC_ATTR_CTIME;
    _IO_SET_WRITE_NBYTES(ctp, count);
    return _RESMGR_NPARTS(0);
}

int main(void)
{
    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = register_open;
    io_funcs.read = register_read;
    io_funcs.write = register_write;

    iofunc_attr_init(&register_attr, S_IFREG | 0666, NULL, NULL);
    register_attr.nbytes = REGISTER_CAPACITY;

    resmgr_attr_t resmgr_attr = { 0 };
    resmgr_attr.nparts_max = 1;
    if (resmgr_attach(dispatch, &resmgr_attr, "/dev/ai-register-1",
                      _FTYPE_ANY, 0, &connect_funcs, &io_funcs,
                      &register_attr) == -1) {
        perror("resmgr_attach");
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