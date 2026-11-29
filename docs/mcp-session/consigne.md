Sur ce fragment C synthétique QNX 8.0, appelle uniquement MCP qxprobe probe_source, explain_rule pour QX005, puis probe_source sur le fragment corrigé. Aucun shell ni accès de fichier. Donne le code corrigé et le nombre de QX005 avant et après.

```c
#include <sys/resmgr.h>

void mount_demo(dispatch_t *dpp, resmgr_attr_t *attr,
                resmgr_connect_funcs_t *connect, resmgr_io_funcs_t *io,
                void *handle)
{
    resmgr_attach(dpp, attr, "dev/qx-demo", _FTYPE_ANY, 0, connect, io, handle);
}
```
