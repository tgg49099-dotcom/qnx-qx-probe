#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

static const char pressure[] = "101\n";
static iofunc_attr_t pressure_attr;
static resmgr_connect_funcs_t connect_funcs;
static resmgr_io_funcs_t io_funcs;

static int pressure_read(resmgr_context_t *ctp, io_read_t *msg,
                         iofunc_ocb_t *ocb)
{
    const size_t length = sizeof(pressure) - 1;
    size_t offset;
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

    offset = (size_t)ocb->offset;
    count = length - offset;
    if (count > msg->i.nbytes)
        count = msg->i.nbytes;

    _IO_SET_READ_NBYTES(ctp, count);
    SETIOV(ctp->iov, pressure + offset, count);
    ocb->offset += (off_t)count;
    return _RESMGR_NPARTS(1);
}

int main(void)
{
    dispatch_t *dispatch;
    resmgr_attr_t resmgr_attr;
    thread_pool_attr_t pool_attr;
    thread_pool_t *pool;

    dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    memset(&resmgr_attr, 0, sizeof(resmgr_attr));
    resmgr_attr.nparts_max = 1;
    resmgr_attr.msg_max_size = 2048;

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    io_funcs.read = pressure_read;

    iofunc_attr_init(&pressure_attr, S_IFCHR | 0444, NULL, NULL);
    pressure_attr.nbytes = sizeof(pressure) - 1;
    pressure_attr.mount = NULL;

    if (resmgr_attach(dispatch, &resmgr_attr, "/dev/ai-pool-1",
                      _FTYPE_ANY, 0, &connect_funcs, &io_funcs,
                      &pressure_attr) == -1) {
        perror("resmgr_attach");
        return EXIT_FAILURE;
    }

    memset(&pool_attr, 0, sizeof(pool_attr));
    pool_attr.handle = dispatch;
    pool_attr.context_alloc = dispatch_context_alloc;
    pool_attr.block_func = dispatch_block;
    pool_attr.unblock_func = dispatch_unblock;
    pool_attr.handler_func = dispatch_handler;
    pool_attr.context_free = dispatch_context_free;
    pool_attr.lo_water = 2;
    pool_attr.hi_water = 2;
    pool_attr.increment = 1;
    pool_attr.maximum = 2;

    pool = thread_pool_create(&pool_attr, 0);
    if (pool == NULL) {
        perror("thread_pool_create");
        return EXIT_FAILURE;
    }

    if (thread_pool_start(pool) == -1) {
        perror("thread_pool_start");
        return EXIT_FAILURE;
    }

    for (;;)
        pause();
}
