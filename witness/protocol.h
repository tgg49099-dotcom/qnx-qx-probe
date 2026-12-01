#ifndef QX_WITNESS_PROTOCOL_H
#define QX_WITNESS_PROTOCOL_H

#include <devctl.h>
#include <sys/iomsg.h>

#define QX_REF_PATH "/dev/qx-ref"
#define QX_UNKNOWN_XTYPE _IO_XTYPE_MASK
#define QX_UNKNOWN_DCMD __DION(_DCMD_MISC, 255)

struct qx_positioned_read {
    struct _io_read read;
    struct _xtype_offset position;
};

struct qx_seek_read {
    struct _io_lseek seek;
    struct _io_read read;
};

enum qx_fault {
    QX_GOOD,
    QX_READ_ACCESS,
    QX_WRITE_ACCESS,
    QX_REPLY_BOUND,
    QX_UNKNOWN_TYPE,
    QX_POSITIONED_EOF,
    QX_UNKNOWN_CONTROL,
    QX_POSITION_PRESERVED,
    QX_COMBINE_ORDER,
    QX_ZERO_READ,
    QX_OCB_RELEASE
};

#endif
