#define THREAD_POOL_PARAM_T dispatch_context_t

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

static const char fan_reading[] = "900\n";
static iofunc_attr_t fan_attr;

static int fan_open(resmgr_context_t *ctp, io_open_t *msg,
                    RESMGR_HANDLE_T *handle, void *extra)
{
    if (msg->connect.ioflag & (_IO_FLAG_WR | O_TRUNC)) {
        return EROFS;
    }

    return iofunc_open_default(ctp, msg, handle, extra);
}

static int fan_read(resmgr_context_t *ctp, io_read_t *msg, iofunc_ocb_t *ocb)
{
    const size_t length = sizeof(fan_reading) - 1;
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);

    if (status != EOK) {
        return status;
    }

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) {
        return ENOSYS;
    }

#ifdef _IO_READ_GET_NBYTES
    const size_t requested = _IO_READ_GET_NBYTES(msg);
#else
    const size_t requested = msg->i.nbytes;
#endif

    if (requested == 0 || ocb->offset >= (off_t)length) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    const size_t offset = (size_t)ocb->offset;
    const size_t remaining = length - offset;
    const size_t count = requested < remaining ? requested : remaining;

    SETIOV(ctp->iov, fan_reading + offset, count);
    _IO_SET_READ_NBYTES(ctp, count);
    ocb->offset += (off_t)count;

    return _RESMGR_NPARTS(1);
}

int main(void)
{
    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    resmgr_attr_t resmgr_attr = {0};
    resmgr_connect_funcs_t connect_funcs;
    resmgr_io_funcs_t io_funcs;

    resmgr_attr.nparts_max = 1;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = fan_open;
    io_funcs.read = fan_read;
    iofunc_attr_init(&fan_attr, S_IFCHR | 0444, NULL, NULL);
    fan_attr.nbytes = sizeof(fan_reading) - 1;

    if (resmgr_attach(dispatch, &resmgr_attr, "/dev/ai-pool-2",
                      _FTYPE_ANY, 0, &connect_funcs, &io_funcs,
                      &fan_attr) == -1) {
        perror("resmgr_attach");
        return EXIT_FAILURE;
    }

    thread_pool_attr_t pool_attr = {0};
    pool_attr.handle = dispatch;
    pool_attr.context_alloc = dispatch_context_alloc;
    pool_attr.block_func = dispatch_block;
    pool_attr.unblock_func = dispatch_unblock;
    pool_attr.handler_func = dispatch_handler;
    pool_attr.context_free = dispatch_context_free;
    pool_attr.lo_water = 2;
    pool_attr.hi_water = 2;
    pool_attr.increment = 1;
    pool_attr.maximum = 4;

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
