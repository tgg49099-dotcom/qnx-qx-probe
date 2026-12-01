#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>

static iofunc_attr_t attribute;
static const char value[] = "900\n";

static int read_node(resmgr_context_t *ctp, io_read_t *msg, iofunc_ocb_t *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    const char *data = value;
    off_t length = sizeof(value) - 1;
    size_t count = 0;
    if (ocb->offset >= 0 && ocb->offset < length) {
        size_t remaining = length - ocb->offset;
        count = msg->i.nbytes < remaining ? msg->i.nbytes : remaining;
    }
    _IO_SET_READ_NBYTES(ctp, count);
    if (!count)
        return _RESMGR_NPARTS(0);
    const char *start = data + ocb->offset;
    ocb->offset += count;
    return _RESMGR_PTR(ctp, start, count);
}

int main(void)
{
    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL)
        return EXIT_FAILURE;
    resmgr_connect_funcs_t connect;
    resmgr_io_funcs_t io;
    resmgr_attr_t resources = {.nparts_max = 1, .msg_max_size = 2048};
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect, _RESMGR_IO_NFUNCS, &io);
    io.read = read_node;


    iofunc_attr_init(&attribute, S_IFCHR | 0444, NULL, NULL);
    attribute.nbytes = sizeof(value) - 1;
    if (resmgr_attach(dispatch, &resources, "/dev/ai-pool-2", _FTYPE_ANY, 0,
                      &connect, &io, &attribute) == -1)
        return EXIT_FAILURE;

    thread_pool_attr_t config = {0};
    config.handle = dispatch;
    config.context_alloc = dispatch_context_alloc;
    config.block_func = dispatch_block;
    config.unblock_func = dispatch_unblock;
    config.handler_func = dispatch_handler;
    config.context_free = dispatch_context_free;
    config.lo_water = 2;
    config.hi_water = 2;
    config.increment = 1;
    config.maximum = 2;
    thread_pool_t *pool = thread_pool_create(&config, POOL_FLAG_EXIT_SELF);
    if (!pool)
        return EXIT_FAILURE;
    thread_pool_start(pool);
    return EXIT_FAILURE;
}
