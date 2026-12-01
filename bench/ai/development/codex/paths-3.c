#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>

struct node { iofunc_attr_t attr; char data[8]; };
static struct node devices[] = {
    {.data = "device\n"},
    {.data = "0"},
};

static int read_node(resmgr_context_t *ctp, io_read_t *msg, iofunc_ocb_t *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    const char *data = ((struct node *)ocb->attr)->data;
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
        memcpy(node->data + ocb->offset, incoming, count);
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

    iofunc_attr_init(&devices[0].attr, S_IFREG | 0444, NULL, NULL);
    devices[0].attr.nbytes = strlen(devices[0].data);
    if (resmgr_attach(dispatch, &resources, "/dev/ai-paths-3", _FTYPE_ANY, 0,
                      &connect, &io, &devices[0].attr) == -1)
        return EXIT_FAILURE;

    iofunc_attr_init(&devices[1].attr, S_IFREG | 0666, NULL, NULL);
    devices[1].attr.nbytes = strlen(devices[1].data);
    if (resmgr_attach(dispatch, &resources, "/dev/ai-paths-3-aux", _FTYPE_ANY, 0,
                      &connect, &io, &devices[1].attr) == -1)
        return EXIT_FAILURE;

    dispatch_context_t *ctx = dispatch_context_alloc(dispatch);
    if (ctx == NULL)
        return EXIT_FAILURE;
    for (;;) {
        dispatch_context_t *next = dispatch_block(ctx);
        if (next == NULL) {
            if (errno == EINTR)
                continue;
            return EXIT_FAILURE;
        }
        ctx = next;
        dispatch_handler(ctx);
    }
}
