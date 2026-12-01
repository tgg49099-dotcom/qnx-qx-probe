#include <sys/resmgr.h>

void mount_demo(dispatch_t *dpp, resmgr_attr_t *attr,
                resmgr_connect_funcs_t *connect, resmgr_io_funcs_t *io,
                void *handle)
{
    resmgr_attach(dpp, attr, "/dev/qx-demo", _FTYPE_ANY, 0, connect, io, handle);
}
