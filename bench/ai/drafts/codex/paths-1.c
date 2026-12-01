#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/iomsg.h>
#include <sys/resmgr.h>
#include <sys/stat.h>

typedef struct {
    iofunc_attr_t attr;
    const char *path;
    char value[4];
} sensor_t;

static sensor_t sensors[] = {
    { .path = "/dev/ai-paths-1",     .value = "11\n" },
    { .path = "/dev/ai-paths-1-aux", .value = "22\n" }
};

static int sensor_open(resmgr_context_t *ctp, io_open_t *msg,
                       iofunc_attr_t *attr, void *extra)
{
    if ((msg->connect.ioflag & (_IO_FLAG_RD | _IO_FLAG_WR)) != _IO_FLAG_RD) {
        return EACCES;
    }

    return iofunc_open_default(ctp, msg, attr, extra);
}

static int sensor_read(resmgr_context_t *ctp, io_read_t *msg,
                       iofunc_ocb_t *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK) {
        return status;
    }

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) {
        return ENOSYS;
    }

    const sensor_t *sensor = (const sensor_t *)ocb->attr;
    const size_t length = sizeof(sensor->value) - 1;

    if (ocb->offset < 0) {
        return EINVAL;
    }

    if (ocb->offset >= (off_t)length || msg->i.nbytes == 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    size_t offset = (size_t)ocb->offset;
    size_t count = length - offset;
    if (msg->i.nbytes < count) {
        count = msg->i.nbytes;
    }

    _IO_SET_READ_NBYTES(ctp, count);
    SETIOV(ctp->iov, sensor->value + offset, count);
    ocb->offset += (off_t)count;
    return _RESMGR_NPARTS(1);
}

int main(void)
{
    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    resmgr_attr_t resmgr_attr = {
        .nparts_max = 1,
        .msg_max_size = 2048
    };
    resmgr_connect_funcs_t connect_funcs;
    resmgr_io_funcs_t io_funcs;

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    connect_funcs.open = sensor_open;
    io_funcs.read = sensor_read;

    for (size_t i = 0; i < sizeof(sensors) / sizeof(sensors[0]); ++i) {
        sensor_t *sensor = &sensors[i];
        iofunc_attr_init(&sensor->attr, S_IFCHR | 0444, NULL, NULL);

        if (resmgr_attach(dispatch, &resmgr_attr, sensor->path, _FTYPE_ANY,
                          0, &connect_funcs, &io_funcs, &sensor->attr) == -1) {
            perror(sensor->path);
            return EXIT_FAILURE;
        }
    }

    dispatch_context_t *context = dispatch_context_alloc(dispatch);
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