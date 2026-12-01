#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <pthread.h>

struct node { iofunc_attr_t attr; char data[8]; };
static struct node devices[] = {
    {.data = "N"},
};
static pthread_mutex_t state_lock = PTHREAD_MUTEX_INITIALIZER;

static int read_node(resmgr_context_t *ctp, io_read_t *msg, iofunc_ocb_t *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    char snapshot[8];
    pthread_mutex_lock(&state_lock);
    memcpy(snapshot, ((struct node *)ocb->attr)->data, sizeof(snapshot));
    pthread_mutex_unlock(&state_lock);
    const char *data = snapshot;
    off_t length = ocb->attr->nbytes;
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

static int write_node(resmgr_context_t *ctp, io_write_t *msg, iofunc_ocb_t *ocb)
{
    int status = iofunc_write_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    struct node *node = (struct node *)ocb->attr;
    if (ocb->offset < 0 || ocb->offset > node->attr.nbytes)
        return EINVAL;
    size_t room = node->attr.nbytes - ocb->offset;
    size_t count = msg->i.nbytes < room ? msg->i.nbytes : room;
    if (msg->i.nbytes && !count)
        return ENOSPC;
    if (count) {
        char incoming[sizeof(node->data)];
        int received = resmgr_msgread(ctp, incoming, count, sizeof(msg->i));
        if (received < 0)
            return errno;
        if ((size_t)received != count)
            return EIO;
        pthread_mutex_lock(&state_lock);
        memcpy(node->data + ocb->offset, incoming, count);
        pthread_mutex_unlock(&state_lock);
        ocb->offset += count;
    }
    _IO_SET_WRITE_NBYTES(ctp, count);
    return _RESMGR_NPARTS(0);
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
    io.write = write_node;

    iofunc_attr_init(&devices[0].attr, S_IFREG | 0666, NULL, NULL);
    devices[0].attr.nbytes = strlen(devices[0].data);
    if (resmgr_attach(dispatch, &resources, "/dev/ai-pool-3", _FTYPE_ANY, 0,
                      &connect, &io, &devices[0].attr) == -1)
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
