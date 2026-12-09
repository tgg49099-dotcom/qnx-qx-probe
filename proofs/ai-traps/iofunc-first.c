/* QX-PROBE AI-trap check: <sys/iofunc.h> BEFORE <sys/dispatch.h>. */
#include <sys/iofunc.h>
#include <sys/dispatch.h>

/* The same OCB access as the failing AI drafts. */
off_t trap_offset(RESMGR_OCB_T *ocb)
{
    return ocb->offset;
}
/* Expected: builds, RESMGR_OCB_T is the iofunc OCB here. */
