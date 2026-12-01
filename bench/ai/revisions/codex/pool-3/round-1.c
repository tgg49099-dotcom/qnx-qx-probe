#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

enum { REGISTER_CAPACITY = 1 };

static unsigned char register_value = 'N';
static _Thread_local unsigned char read_snapshot;

/*
 * The default iofunc lock and unlock handlers serialize access to the
 * device attribute. Register data and OCB offsets are accessed under
 * that lock. Each worker keeps its own read reply byte.
 */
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

    read_snapshot = register_value;
    ++ocb->offset;
    ocb->attr->flags |= IOFUNC_ATTR_ATIME;

    _IO_SET_READ_NBYTES(ctp, 1);
    SETIOV(ctp->iov, &read_snapshot, sizeof(read_snapshot));
    return _RESMGR_NPARTS(1);
}

static int register_write(resmgr_context_t *ctp, io_write_t *msg,
                          iofunc_ocb_t *ocb)
{
    unsigned char value;
    int status = iofunc_write_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    if (msg->i.nbytes == 0) {
        _IO_SET_WRITE_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    if (ocb->offset < 0)
        return EINVAL;

    if (ocb->offset >= REGISTER_CAPACITY)
        return ENOSPC;

    /* Only one byte fits. Report a short write for a larger request. */
    int received = resmgr_msgread(ctp, &value, sizeof(value), sizeof(msg->i));
    if (received == -1)
        return errno;
    if (received != sizeof(value))
        return EIO;

    register_value = value;
    ++ocb->offset;
    ocb->attr->flags |= IOFUNC_ATTR_MTIME | IOFUNC_ATTR_CTIME;

    _IO_SET_WRITE_NBYTES(ctp, 1);
    return _RESMGR_NPARTS(0);
}

int main(void)
{
    static iofunc_attr_t device_attr;
    static resmgr_connect_funcs_t connect_funcs;
    static resmgr_io_funcs_t io_funcs;
    resmgr_attr_t resmgr_attr = {0};
    thread_pool_attr_t pool_attr = {0};

    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    io_funcs.read = register_read;
    io_funcs.write = register_write;

    iofunc_attr_init(&device_attr, S_IFCHR | 0666, NULL, NULL);
    device_attr.nbytes = REGISTER_CAPACITY;

    resmgr_attr.nparts_max = 1;
    resmgr_attr.msg_max_size = 2048;

    if (resmgr_attach(dispatch, &resmgr_attr, "/dev/ai-pool-3",
                      _FTYPE_ANY, 0, &connect_funcs, &io_funcs,
                      &device_attr) == -1) {
        perror("resmgr_attach");
        return EXIT_FAILURE;
    }

    pool_attr.handle = dispatch;
    pool_attr.context_alloc = dispatch_context_alloc;
    pool_attr.block_func = dispatch_block;
    pool_attr.unblock_func = dispatch_unblock;
    pool_attr.handler_func = dispatch_handler;
    pool_attr.context_free = dispatch_context_free;
    pool_attr.lo_water = 2;
    pool_attr.hi_water = 4;
    pool_attr.increment = 1;
    pool_attr.maximum = 8;

    thread_pool_t *pool = thread_pool_create(&pool_attr, POOL_FLAG_USE_SELF);
    if (pool == NULL) {
        perror("thread_pool_create");
        return EXIT_FAILURE;
    }

    if (thread_pool_start(pool) == -1) {
        perror("thread_pool_start");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
