#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>

enum { REGISTER_CAPACITY = 1 };

struct byte_register {
    iofunc_attr_t attr;
    unsigned char value;
};

static int register_open(resmgr_context_t *ctp, io_open_t *msg,
                         RESMGR_HANDLE_T *handle, void *extra)
{
    struct byte_register *reg = (struct byte_register *)handle;
    int status = iofunc_open_default(ctp, msg, &reg->attr, extra);

    /* Opening a fixed-capacity register always preserves its size. */
    reg->attr.nbytes = REGISTER_CAPACITY;
    return status;
}

static int register_read(resmgr_context_t *ctp, io_read_t *msg,
                         iofunc_ocb_t *ocb)
{
    struct byte_register *reg = (struct byte_register *)ocb->attr;
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);

    if (status != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    if (ocb->offset < 0)
        return EINVAL;

#ifdef _IO_READ_GET_NBYTES
    if (_IO_READ_GET_NBYTES(msg) == 0 || ocb->offset >= REGISTER_CAPACITY) {
#else
    if (msg->i.nbytes == 0 || ocb->offset >= REGISTER_CAPACITY) {
#endif
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    _IO_SET_READ_NBYTES(ctp, 1);
    SETIOV(ctp->iov, &reg->value, 1);
    ++ocb->offset;
    reg->attr.flags |= IOFUNC_ATTR_ATIME;
    return _RESMGR_NPARTS(1);
}

static int register_write(resmgr_context_t *ctp, io_write_t *msg,
                          iofunc_ocb_t *ocb)
{
    struct byte_register *reg = (struct byte_register *)ocb->attr;
    unsigned char value;
    int status = iofunc_write_verify(ctp, msg, ocb, NULL);

    if (status != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

#ifdef _IO_WRITE_GET_NBYTES
    if (_IO_WRITE_GET_NBYTES(msg) == 0) {
#else
    if (msg->i.nbytes == 0) {
#endif
        _IO_SET_WRITE_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    if (ocb->offset < 0)
        return EINVAL;

    if ((ocb->ioflag & O_APPEND) != 0 || ocb->offset >= REGISTER_CAPACITY)
        return ENOSPC;

    status = resmgr_msgread(ctp, &value, sizeof(value), sizeof(msg->i));
    if (status == -1)
        return errno;
    if (status != 1)
        return EIO;

    reg->value = value;
    ++ocb->offset;
    reg->attr.flags |= IOFUNC_ATTR_MTIME | IOFUNC_ATTR_CTIME;
    _IO_SET_WRITE_NBYTES(ctp, 1);
    return _RESMGR_NPARTS(0);
}

static int register_space(resmgr_context_t *ctp, io_space_t *msg,
                          iofunc_ocb_t *ocb)
{
    (void)ctp;
    (void)msg;
    (void)ocb;
    return ENOSYS;
}

int main(void)
{
    static const char *const paths[] = {
        "/dev/ai-paths-2",
        "/dev/ai-paths-2-aux"
    };
    static struct byte_register registers[] = {
        { .value = 'A' },
        { .value = 'B' }
    };
    static resmgr_connect_funcs_t connect_funcs;
    static resmgr_io_funcs_t io_funcs;
    resmgr_attr_t resmgr_attr = { 0 };
    dispatch_t *dispatch;
    dispatch_context_t *context;
    size_t i;

    dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    resmgr_attr.nparts_max = 1;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = register_open;
    io_funcs.read = register_read;
    io_funcs.write = register_write;
    io_funcs.space = register_space;

    for (i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        iofunc_attr_init(&registers[i].attr, S_IFREG | 0666, NULL, NULL);
        registers[i].attr.nbytes = REGISTER_CAPACITY;

        if (resmgr_attach(dispatch, &resmgr_attr, paths[i], _FTYPE_ANY, 0,
                          &connect_funcs, &io_funcs,
                          &registers[i].attr) == -1) {
            perror(paths[i]);
            dispatch_destroy(dispatch);
            return EXIT_FAILURE;
        }
    }

    context = dispatch_context_alloc(dispatch);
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