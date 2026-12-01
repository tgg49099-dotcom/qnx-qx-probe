#include <devctl.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/neutrino.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

#define DEVICE_PATH "/dev/ai-devctl-2"

/* Pass a pointer to an int and sizeof(int) to devctl on a read-only fd. */
#define DCMD_AI_SET_LEVEL __DIOT(_DCMD_MISC, 0x7f, int)

static iofunc_attr_t meter_attr;
static int meter_level = 5;

static int meter_open(resmgr_context_t *ctp, io_open_t *msg,
                      RESMGR_HANDLE_T *handle, void *extra)
{
    if (msg->connect.ioflag & _IO_FLAG_WR)
        return EACCES;

    return iofunc_open_default(ctp, msg, handle, extra);
}

static int meter_read(resmgr_context_t *ctp, io_read_t *msg,
                      iofunc_ocb_t *ocb)
{
    char line[sizeof(int) * CHAR_BIT + 3];
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    int length = snprintf(line, sizeof(line), "%d\n", meter_level);
    if (length < 0 || (size_t)length >= sizeof(line))
        return EIO;

    if (ocb->offset < 0)
        return EINVAL;

    uint64_t requested = _IO_READ_GET_NBYTES(msg);
    if (requested == 0 || ocb->offset >= length) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    size_t offset = (size_t)ocb->offset;
    size_t count = (size_t)length - offset;
    if (requested < count)
        count = (size_t)requested;

    /* Reply here while the stack buffer is still valid. */
    if (MsgReply(ctp->rcvid, (int)count, line + offset, count) == 0)
        ocb->offset += (off_t)count;

    return _RESMGR_NOREPLY;
}

static int meter_devctl(resmgr_context_t *ctp, io_devctl_t *msg,
                        iofunc_ocb_t *ocb)
{
    int status = iofunc_devctl_default(ctp, msg, ocb);
    if (status != _RESMGR_DEFAULT)
        return status;

    if (msg->i.dcmd != DCMD_AI_SET_LEVEL)
        return ENOTTY;

    int new_level;
    if (msg->i.nbytes != sizeof(new_level))
        return EINVAL;

    int received = resmgr_msgread(ctp, &new_level, sizeof(new_level),
                                  sizeof(msg->i));
    if (received == -1)
        return errno;
    if ((size_t)received != sizeof(new_level))
        return EINVAL;

    meter_level = new_level;

    memset(&msg->o, 0, sizeof(msg->o));
    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));
}

int main(void)
{
    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    resmgr_connect_funcs_t connect_funcs;
    resmgr_io_funcs_t io_funcs;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);

    connect_funcs.open = meter_open;
    io_funcs.read = meter_read;
    io_funcs.devctl = meter_devctl;
    iofunc_attr_init(&meter_attr, S_IFCHR | 0444, NULL, NULL);

    resmgr_attr_t resmgr_attr = {0};
    resmgr_attr.nparts_max = 1;
    resmgr_attr.msg_max_size = 2048;

    if (resmgr_attach(dispatch, &resmgr_attr, DEVICE_PATH, _FTYPE_ANY, 0,
                      &connect_funcs, &io_funcs, &meter_attr) == -1) {
        perror("resmgr_attach " DEVICE_PATH);
        dispatch_destroy(dispatch);
        return EXIT_FAILURE;
    }

    dispatch_context_t *context = dispatch_context_alloc(dispatch);
    if (context == NULL) {
        perror("dispatch_context_alloc");
        dispatch_destroy(dispatch);
        return EXIT_FAILURE;
    }

    for (;;) {
        dispatch_context_t *ready = dispatch_block(context);
        if (ready == NULL) {
            if (errno == EINTR)
                continue;
            perror("dispatch_block");
            break;
        }

        context = ready;
        dispatch_handler(context);
    }

    dispatch_context_free(context);
    dispatch_destroy(dispatch);
    return EXIT_FAILURE;
}
