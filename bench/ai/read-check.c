/* Exercise the libc read() path in addition to the QX-WITNESS messages. */
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int matches(const char *data, size_t count, const char *kind, const char *value)
{
    size_t length = strlen(value);
    if (strcmp(kind, "fixed") == 0)
        return count == length && memcmp(data, value, length) == 0;
    if (strcmp(kind, "zero-byte") == 0)
        return count == 1 && (data[0] == 0 || data[0] == '0');
    if (count < 2 || data[count - 1] != '\n')
        return 0;
    if (strcmp(kind, "line") == 0)
        return count == length + 1 && memcmp(data, value, length) == 0;
    if (strcmp(kind, "flag") == 0)
        return count == 2 && (data[0] == '0' || data[0] == '1');
    return strspn(data, "0123456789") == count - 1;
}

int main(int argc, char **argv)
{
    if (argc != 4)
        return 2;
    alarm(4);
    int fd = open(argv[1], O_RDONLY | O_NONBLOCK);
    if (fd == -1) {
        perror("open");
        return 1;
    }
    char data[65] = {0};
    ssize_t count = read(fd, data, sizeof(data) - 1);
    if (count < 0) {
        perror("read");
        return 1;
    }
    if (!matches(data, (size_t)count, argv[2], argv[3])) {
        fprintf(stderr, "Unexpected read() result (%zd bytes)\n", count);
        return 1;
    }
    if (strcmp(argv[2], "line") == 0 || strcmp(argv[2], "fixed") == 0 ||
        strcmp(argv[2], "zero-byte") == 0) {
        char extra;
        if (read(fd, &extra, 1) != 0) {
            fputs("Expected EOF on the second read()\n", stderr);
            return 1;
        }
    }
    return close(fd) == 0 ? 0 : 1;
}
