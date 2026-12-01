English translation of the original session prompt.

For this synthetic QNX 8.0 C excerpt, use only the qxprobe MCP tools. Call probe_source, explain_rule for QX005, then probe_source on the corrected excerpt. Use neither a shell nor file access. Return the corrected code and the QX005 counts before and after.

```c
#include <sys/resmgr.h>

void mount_demo(dispatch_t *dpp, resmgr_attr_t *attr,
                resmgr_connect_funcs_t *connect, resmgr_io_funcs_t *io,
                void *handle)
{
    resmgr_attach(dpp, attr, "dev/qx-demo", _FTYPE_ANY, 0, connect, io, handle);
}
```
