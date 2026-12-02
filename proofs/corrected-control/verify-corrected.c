#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/utsname.h>
#include <unistd.h>

static int check(int mode, const char *label, ssize_t expected, int expected_errno)
{
    int fd = open("/dev/qxprobe-thermal-control", mode);
    if (fd < 0) {
        perror("open");
        return 1;
    }
    char payload[16] = {0};
    errno = 0;
    ssize_t value = read(fd, payload, sizeof payload);
    int error = errno;
    close(fd);
    printf("%s open=ok read=%zd errno=%d\n", label, value, error);
    return value != expected || error != expected_errno ||
           (expected > 0 && strcmp(payload, "42.25") != 0);
}

int main(void)
{
    struct utsname identity;
    if (uname(&identity) != 0)
        return 2;
    printf("QEMU, pas un Pi: %s %s %s\n", identity.sysname, identity.release,
           identity.machine);
    int read_status = check(O_RDONLY, "O_RDONLY", 5, 0);
    int write_status = check(O_WRONLY, "O_WRONLY", -1, EBADF);
    printf("CORRECTED_CONTROL_COMPLETE result=%d\n", read_status | write_status);
    return read_status | write_status;
}
