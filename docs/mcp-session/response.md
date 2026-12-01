English translation of the original session response.

qxprobe reported **1 QX005 before the correction and 0 after**. Adding the initial `/` makes the mount path absolute.

```c
#include <sys/resmgr.h>

void mount_demo(dispatch_t *dpp, resmgr_attr_t *attr,
                resmgr_connect_funcs_t *connect, resmgr_io_funcs_t *io,
                void *handle)
{
    resmgr_attach(dpp, attr, "/dev/qx-demo", _FTYPE_ANY, 0, connect, io, handle);
}
```
