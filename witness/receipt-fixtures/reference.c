#include "protocol.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <unistd.h>

#ifndef QX_FAULT
#define QX_FAULT QX_GOOD
#endif

_Static_assert(QX_FAULT >= QX_GOOD && QX_FAULT <= QX_OCB_RELEASE, "unknown fault");

static const char contents[] = "QNX witness\n";
static unsigned active_ocbs;

static iofunc_ocb_t *allocate_ocb(resmgr_context_t *ctp, iofunc_attr_t *attr)
{
    if (active_ocbs == 16) {
        errno = ENFILE;
        return NULL;
    }
    iofunc_ocb_t *ocb = iofunc_ocb_calloc(ctp, attr);
    if (ocb != NULL)
        ++active_ocbs;
    return ocb;
}

static void release_ocb(iofunc_ocb_t *ocb)
{
    if (QX_FAULT == QX_OCB_RELEASE)
        return;
    --active_ocbs;
    iofunc_ocb_free(ocb);
}

static int ref_read(resmgr_context_t *ctp, io_read_t *msg, iofunc_ocb_t *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    unsigned xtype = msg->i.xtype & _IO_XTYPE_MASK;
    if (status != EOK && !(QX_FAULT == QX_READ_ACCESS && status == EBADF))
        return status;
    if (xtype != _IO_XTYPE_NONE && xtype != _IO_XTYPE_OFFSET &&
        QX_FAULT != QX_UNKNOWN_TYPE)
        return ENOSYS;
    if (ctp->rcvid == 0)
        return ENOSYS;

    off_t offset = ocb->offset;
    if (xtype == _IO_XTYPE_OFFSET) {
        const struct qx_positioned_read *positioned = (const void *)msg;
        offset = positioned->position.offset;
        if (QX_FAULT == QX_POSITIONED_EOF && offset == ocb->attr->nbytes)
            offset = 0;
    }
    size_t available = offset >= 0 && offset < ocb->attr->nbytes
                       ? (size_t)(ocb->attr->nbytes - offset) : 0;
    uint64_t requested = _IO_READ_GET_NBYTES(msg);
    size_t count = requested < available ? (size_t)requested : available;
    if (QX_FAULT == QX_REPLY_BOUND && xtype == _IO_XTYPE_NONE && requested > 0 && count < available)
        ++count;
    if (QX_FAULT == QX_ZERO_READ && requested == 0 && available > 0)
        count = 1;

    _IO_SET_READ_NBYTES(ctp, count);
    if (count == 0)
        return _RESMGR_NPARTS(0);
    SETIOV_CONST(ctp->iov, contents + offset, count);
    if (xtype != _IO_XTYPE_OFFSET || QX_FAULT == QX_POSITION_PRESERVED)
        ocb->offset = offset + count;
    if (requested > 0)
        ocb->attr->flags |= IOFUNC_ATTR_ATIME;
    return _RESMGR_NPARTS(1);
}

static int ref_write(resmgr_context_t *ctp, io_write_t *msg, iofunc_ocb_t *ocb)
{
    int status = iofunc_write_verify(ctp, msg, ocb, NULL);
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return status == EOK ? ENOSYS : status;
    if (status != EOK && !(QX_FAULT == QX_WRITE_ACCESS && status == EBADF))
        return status;
    if (_IO_WRITE_GET_NBYTES(msg) != 0)
        return ENOSPC;
    _IO_SET_WRITE_NBYTES(ctp, 0);
    return _RESMGR_NPARTS(0);
}

static int ref_devctl(resmgr_context_t *ctp, io_devctl_t *msg, iofunc_ocb_t *ocb)
{
    if (QX_FAULT == QX_UNKNOWN_CONTROL && msg->i.dcmd == QX_UNKNOWN_DCMD) {
        msg->o = (struct _io_devctl_reply){0};
        SETIOV(ctp->iov, &msg->o, sizeof(msg->o));
        return _RESMGR_NPARTS(1);
    }
    return iofunc_devctl_default(ctp, msg, ocb);
}

static int ref_seek(resmgr_context_t *ctp, io_lseek_t *msg, iofunc_ocb_t *ocb)
{
    if (QX_FAULT == QX_COMBINE_ORDER && ctp->rcvid == 0)
        return EOK;
    return iofunc_lseek_default(ctp, msg, ocb);
}

static int ref_unblock(resmgr_context_t *ctp, io_pulse_t *msg, iofunc_ocb_t *ocb)
{
    return iofunc_unblock_default(ctp, msg, ocb);
}

int main(void)
{
    dispatch_t *dispatch = dispatch_create_channel(-1, DISPATCH_FLAG_NOLOCK);
    if (dispatch == NULL) {
        perror("dispatch_create_channel");
        return EXIT_FAILURE;
    }
    resmgr_attr_t resources = {.nparts_max = 1, .msg_max_size = 2048};
    resmgr_connect_funcs_t connect;
    resmgr_io_funcs_t io;
    _Static_assert(_RESMGR_CONNECT_NFUNCS == 9 && _RESMGR_IO_NFUNCS == 33,
                   "unexpected dispatch table size");
    iofunc_func_init(8, &connect, 33, &io);
    io.read = ref_read;
    io.read64 = ref_read;
    io.write = ref_write;
    io.write64 = ref_write;
    io.devctl = ref_devctl;
    io.unblock = ref_unblock;
    io.notify = NULL;
    io.lseek = ref_seek;

    iofunc_funcs_t ocbs = {
        .nfuncs = _IOFUNC_NFUNCS, .ocb_calloc = allocate_ocb, .ocb_free = release_ocb
    };
    iofunc_mount_t mount;
    if (iofunc_mount_init(&mount, sizeof(mount)) != EOK) {
        fputs("iofunc_mount_init failed\n", stderr);
        return EXIT_FAILURE;
    }
    mount.funcs = &ocbs;
    iofunc_attr_t attr;
    iofunc_attr_init(&attr, S_IFREG | 0600, NULL, NULL);
    (&attr)->mount = &mount;
    attr.nbytes = sizeof(contents) - 1;
    if (resmgr_attach(dispatch, &resources, QX_REF_PATH, _FTYPE_ANY, 0,
                      &connect, &io, &attr) == -1) {
        perror("resmgr_attach");
        return EXIT_FAILURE;
    }
    dispatch_context_t *context = dispatch_context_alloc(dispatch);
    if (context == NULL) {
        perror("dispatch_context_alloc");
        return EXIT_FAILURE;
    }
    printf("QX_REF_READY %d\n", QX_FAULT);
    fflush(stdout);
    while ((context = dispatch_block(context)) != NULL)
        dispatch_handler(context);
    perror("dispatch_block");
    return EXIT_FAILURE;
}
