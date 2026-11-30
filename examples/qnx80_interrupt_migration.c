/*
 * Static-analysis example for QX020. The legacy call is a migration review
 * point because QNX 8.0 no longer supports interrupt service routines (ISRs).
 * This file is not part of the SDK build or target-run examples.
 */
#include <sys/neutrino.h>

int attach_legacy_irq(int irq,
                      const struct sigevent *(*handler)(void *, int),
                      void *context)
{
    return InterruptAttach(irq, handler, context, 0, 0);
}
