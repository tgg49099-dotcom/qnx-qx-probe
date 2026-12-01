#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <devctl.h>

#define DCMD_VALUE __DIOTF(_DCMD_MISC, 0x60, int)
static iofunc_attr_t attribute;
static char sample[32];
static int current = 1;

static int read_node(resmgr_context_t *ctp, io_read_t *msg, iofunc_ocb_t *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    int length = snprintf(sample, sizeof(sample), "%d\n", current);
    const char *data = sample;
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

static int control_node(resmgr_context_t *ctp, io_devctl_t *msg, iofunc_ocb_t *ocb)
{
    int status = iofunc_devctl_default(ctp, msg, ocb);
    if (status != _RESMGR_DEFAULT)
        return status;
    if (msg->i.dcmd != DCMD_VALUE)
        return ENOTTY;
    if (msg->i.nbytes != sizeof(int))
        return EINVAL;
    int *value = _DEVCTL_DATA(msg->i);
    int previous = current;
    current = *value;
    *value = previous;
    memset(&msg->o, 0, sizeof(msg->o));
    msg->o.nbytes = sizeof(int);
    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o) + sizeof(int));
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
    io.devctl = control_node;

    iofunc_attr_init(&attribute, S_IFCHR | 0444, NULL, NULL);
    attribute.nbytes = 2;
    if (resmgr_attach(dispatch, &resources, "/dev/ai-devctl-3", _FTYPE_ANY, 0,
                      &connect, &io, &attribute) == -1)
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
