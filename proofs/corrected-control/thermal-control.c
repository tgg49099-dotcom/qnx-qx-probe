/* QNX x86-64 control with a fixed temperature and a verified read handler. */
#include <stdio.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/resmgr.h>

static resmgr_connect_funcs_t connect_funcs;
static resmgr_io_funcs_t io_funcs;
static iofunc_attr_t node;

static int thermal_read(resmgr_context_t *ctp, io_read_t *msg, iofunc_ocb_t *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;

    size_t requested = msg->i.nbytes;
    if (requested == 0 || ocb->offset != 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return EOK;
    }

    /* The reply uses the incoming message buffer, as in the thermal sample.
       The fixed temperature replaces the board-specific mailbox call. */
    int count = snprintf((char *)msg, ctp->msg_max_size, "%.2f", 42.25);
    if (count < 0 || (size_t)count >= ctp->msg_max_size)
        return EIO;
    size_t replied = (size_t)count < requested ? (size_t)count : requested;
    ocb->offset = replied;
    _IO_SET_READ_NBYTES(ctp, replied);
    return _RESMGR_PTR(ctp, msg, replied);
}

int main(void)
{
    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL)
        return 2;

    resmgr_attr_t attributes = {.nparts_max = 1, .msg_max_size = 1024};
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    io_funcs.read = thermal_read;
    iofunc_attr_init(&node, S_IFNAM | 0664, NULL, NULL);
    if (resmgr_attach(dispatch, &attributes, "/dev/qxprobe-thermal-control",
                      _FTYPE_ANY, 0, &connect_funcs, &io_funcs, &node) < 0)
        return 2;

    dispatch_context_t *context = dispatch_context_alloc(dispatch);
    if (context == NULL)
        return 2;
    while ((context = dispatch_block(context)) != NULL)
        dispatch_handler(context);
    return 2;
}
