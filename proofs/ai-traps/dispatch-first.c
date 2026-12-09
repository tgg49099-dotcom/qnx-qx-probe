/* QX-PROBE AI-trap check: <sys/dispatch.h> BEFORE <sys/iofunc.h>. */
#include <sys/dispatch.h>
#include <sys/iofunc.h>

/* The same OCB access as the failing AI drafts. */
off_t trap_offset(RESMGR_OCB_T *ocb)
{
    return ocb->offset;
}
/* Expected: build fails if RESMGR_OCB_T is not the iofunc OCB here. */
