#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/neutrino.h>
#include <sys/utsname.h>

#ifndef WITNESS_IRQ
#error WITNESS_IRQ is required
#endif

static const struct sigevent *legacy_handler(void *area, int id)
{
    (void)area;
    (void)id;
    return NULL;
}

static int report(const char *api, int result, int error)
{
    printf("%s irq=%d ret=%d errno=%d (%s)\n",
           api, WITNESS_IRQ, result, error, strerror(error));
    return result >= 0 && InterruptDetach(result) == -1;
}

int main(void)
{
    struct utsname system;
    if (uname(&system) == -1) {
        perror("uname");
        return 1;
    }
    printf("%s %s %s\n", system.sysname, system.release, system.machine);

    const unsigned flags = _NTO_INTR_FLAGS_EXCLUSIVE | _NTO_INTR_FLAGS_NO_UNMASK;

    errno = 0;
    int legacy = InterruptAttach(WITNESS_IRQ, legacy_handler, NULL, 0, flags);
    if (report("InterruptAttach", legacy, errno))
        return 1;

    errno = 0;
    int thread = InterruptAttachThread(WITNESS_IRQ, flags);
    if (report("InterruptAttachThread", thread, errno) || thread < 0)
        return 1;

    puts("INTERRUPT_PROBE_COMPLETE");
    return fflush(stdout) == EOF;
}
