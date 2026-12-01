#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static iofunc_attr_t identity_attr;
static iofunc_attr_t register_attr;
static const char identity[] = "device\n";
static unsigned char register_byte = 0;

static int node_open(resmgr_context_t *ctp, io_open_t *msg,
                     RESMGR_HANDLE_T *handle, void *extra)
{
    const unsigned original_flags = msg->connect.ioflag;
    int status;

    if (handle == &identity_attr &&
        (original_flags & (_IO_FLAG_WR | O_TRUNC)) != 0) {
        return EACCES;
    }

    /* Opening a fixed-capacity node never changes its size. */
    msg->connect.ioflag = original_flags & ~O_TRUNC;
    status = iofunc_open_default(ctp, msg, handle, extra);
    msg->connect.ioflag = original_flags;
    return status;
}

static int node_read(resmgr_context_t *ctp, io_read_t *msg,
                     iofunc_ocb_t *ocb)
{
    const void *data;
    size_t count = 0;
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);

    if (status != EOK) {
        return status;
    }
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) {
        return ENOSYS;
    }
    if (ocb->offset < 0) {
        return EINVAL;
    }

    if (ocb->offset < ocb->attr->nbytes) {
        count = (size_t)(ocb->attr->nbytes - ocb->offset);
        if (count > msg->i.nbytes) {
            count = msg->i.nbytes;
        }
    }

    _IO_SET_READ_NBYTES(ctp, count);
    if (count == 0) {
        return _RESMGR_NPARTS(0);
    }

    if (ocb->attr == &identity_attr) {
        data = identity + (size_t)ocb->offset;
    } else {
        data = &register_byte;
    }

    ocb->offset += count;
    ocb->attr->flags |= IOFUNC_ATTR_ATIME;
    SETIOV(ctp->iov, data, count);
    return _RESMGR_NPARTS(1);
}

static int node_write(resmgr_context_t *ctp, io_write_t *msg,
                      iofunc_ocb_t *ocb)
{
    off_t offset;
    unsigned char value;
    int received;
    int status = iofunc_write_verify(ctp, msg, ocb, NULL);

    if (status != EOK) {
        return status;
    }
    if (ocb->attr != &register_attr) {
        return EACCES;
    }
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) {
        return ENOSYS;
    }
    if (msg->i.nbytes == 0) {
        _IO_SET_WRITE_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    offset = (ocb->ioflag & O_APPEND) ? ocb->attr->nbytes : ocb->offset;
    if (offset < 0) {
        return EINVAL;
    }
    if (offset >= ocb->attr->nbytes) {
        return ENOSPC;
    }

    received = resmgr_msgread(ctp, &value, sizeof(value), sizeof(msg->i));
    if (received == -1) {
        return errno;
    }
    if (received != sizeof(value)) {
        return EIO;
    }

    register_byte = value;
    ocb->offset = offset + 1;
    ocb->attr->flags |= IOFUNC_ATTR_MTIME | IOFUNC_ATTR_CTIME;
    _IO_SET_WRITE_NBYTES(ctp, 1);
    return _RESMGR_NPARTS(0);
}

int main(void)
{
    static const char identity_path[] = "/dev/ai-paths-3";
    static const char register_path[] = "/dev/ai-paths-3-aux";
    resmgr_attr_t resmgr_attr;
    resmgr_connect_funcs_t connect_funcs;
    resmgr_io_funcs_t io_funcs;
    dispatch_t *dispatch;
    dispatch_context_t *context;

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
    connect_funcs.open = node_open;
    io_funcs.read = node_read;
    io_funcs.write = node_write;

    iofunc_attr_init(&identity_attr, S_IFREG | 0444, NULL, NULL);
    identity_attr.nbytes = sizeof(identity) - 1;

    iofunc_attr_init(&register_attr, S_IFREG | 0666, NULL, NULL);
    register_attr.nbytes = sizeof(register_byte);

    if (resmgr_attach(dispatch, &resmgr_attr, identity_path, _FTYPE_ANY,
                      0, &connect_funcs, &io_funcs, &identity_attr) == -1) {
        perror(identity_path);
        return EXIT_FAILURE;
    }

    if (resmgr_attach(dispatch, &resmgr_attr, register_path, _FTYPE_ANY,
                      0, &connect_funcs, &io_funcs, &register_attr) == -1) {
        perror(register_path);
        return EXIT_FAILURE;
    }

    context = dispatch_context_alloc(dispatch);
    if (context == NULL) {
        perror("dispatch_context_alloc");
        return EXIT_FAILURE;
    }

    for (;;) {
        dispatch_context_t *ready = dispatch_block(context);

        if (ready == NULL) {
            if (errno == EINTR) {
                continue;
            }
            perror("dispatch_block");
            return EXIT_FAILURE;
        }

        context = ready;
        dispatch_handler(context);
    }
}
