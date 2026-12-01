#include "checks.h"
#include "protocol.h"

#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <string.h>
#include <sys/neutrino.h>
#include <sys/stat.h>
#include <unistd.h>

#define LIB "https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/"
#define GUIDE "https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.resmgr/topic/"

_Static_assert(offsetof(struct qx_positioned_read, position) == sizeof(struct _io_read),
               "position must directly follow the read header");
_Static_assert(offsetof(struct qx_seek_read, read) == sizeof(struct _io_lseek),
               "read must directly follow the seek header");

static struct result observed(bool ok, long long value, int error, const char *detail)
{
    return (struct result){ok ? PASS : FAIL, value, error, detail};
}

static struct result skipped(int error, const char *detail)
{
    return (struct result){SKIP, -1, error, detail};
}

int open_target(const char *path, int mode)
{
    return open(path, mode | O_NONBLOCK | O_NOCTTY | O_NOSYMLINK);
}

static struct _io_read read_header(unsigned count, unsigned xtype)
{
    return (struct _io_read){
        .type = _IO_READ, .combine_len = sizeof(struct _io_read),
        .nbytes = count, .xtype = xtype
    };
}

static struct result read_access(int fd)
{
    struct _io_read msg = read_header(1, _IO_XTYPE_NONE);
    char reply;
    long rc = MsgSend(fd, &msg, sizeof(msg), &reply, sizeof(reply));
    int error = rc == -1 ? errno : 0;
    return observed(rc == -1 && error == EBADF, rc, error, "expected EBADF after O_WRONLY open");
}

static struct result write_access(int fd)
{
    const struct _io_write msg = {
        .type = _IO_WRITE, .combine_len = sizeof(msg), .xtype = _IO_XTYPE_NONE
    };
    long rc = MsgSend(fd, &msg, sizeof(msg), NULL, 0);
    int error = rc == -1 ? errno : 0;
    return observed(rc == -1 && error == EBADF, rc, error, "expected EBADF for a header-only write");
}

static struct result reply_bound(int fd)
{
    struct _io_read msg = read_header(1, _IO_XTYPE_NONE);
    unsigned char reply[] = {0, 0xa5, 0x5a, 0xc3};
    const unsigned char tail[] = {0xa5, 0x5a, 0xc3};
    /* Extra reply capacity lets us observe bytes past the requested length. */
    long rc = MsgSend(fd, &msg, sizeof(msg), reply, sizeof(reply));
    int error = rc == -1 ? errno : 0;
    bool intact = memcmp(reply + 1, tail, sizeof(tail)) == 0;
    if (rc == -1 && intact && (error == EAGAIN || error == ENOSYS))
        return skipped(error, "no ordinary read reply");
    return observed(rc >= 0 && rc <= 1 && intact, rc, error,
                    intact ? "expected byte count at most one" : "reply wrote past requested length");
}

static struct result unknown_type(int fd)
{
    struct _io_read msg = read_header(1, QX_UNKNOWN_XTYPE);
    char reply;
    long rc = MsgSend(fd, &msg, sizeof(msg), &reply, sizeof(reply));
    int error = rc == -1 ? errno : 0;
    return observed(rc == -1 && error == ENOSYS, rc, error, "expected ENOSYS for unrecognized xtype");
}

static bool nonempty_regular(int fd, struct stat *info)
{
    return fstat(fd, info) == 0 && S_ISREG(info->st_mode) && info->st_size > 0;
}

static struct result positioned_eof(int fd)
{
    struct stat info;
    if (!nonempty_regular(fd, &info))
        return skipped(0, "requires a nonempty regular resource");
    struct qx_positioned_read msg = {
        .read = read_header(1, _IO_XTYPE_OFFSET),
        .position = {.offset = info.st_size}
    };
    msg.read.combine_len = sizeof(msg);
    unsigned char reply = 0xa5;
    long rc = MsgSend(fd, &msg, sizeof(msg), &reply, sizeof(reply));
    int error = rc == -1 ? errno : 0;
    if (error == ENOSYS || error == ESPIPE)
        return skipped(error, "positioned reads unsupported");
    return observed(rc == 0 && reply == 0xa5, rc, error, "expected empty reply at reported EOF");
}

static struct result unknown_control(int fd)
{
    /* libc translates the resource-manager default response to a devctl error. */
    int rc = devctl(fd, QX_UNKNOWN_DCMD, NULL, 0, NULL);
    return observed(rc == ENOTTY, rc, rc, "expected ENOTTY for the fixture's unused command");
}

static struct result position_preserved(int fd)
{
    struct stat info;
    if (!nonempty_regular(fd, &info))
        return skipped(0, "requires a nonempty regular resource");
    off_t before = lseek(fd, 0, SEEK_CUR);
    if (before == -1)
        return skipped(errno, "no current file position");
    char byte;
    ssize_t rc = pread(fd, &byte, 1, 0);
    int error = rc == -1 ? errno : 0;
    if (error == ENOSYS || error == ESPIPE)
        return skipped(error, "positioned reads unsupported");
    if (rc != 1)
        return observed(false, rc, error, "expected one byte from the start");
    off_t after = lseek(fd, 0, SEEK_CUR);
    return observed(after == before, after, after == -1 ? errno : 0,
                    "expected unchanged current position after pread");
}

static struct result combine_order(int fd)
{
    struct stat info;
    if (!nonempty_regular(fd, &info))
        return skipped(0, "requires a nonempty regular resource");
    struct qx_seek_read msg = {
        .seek = {.type = _IO_LSEEK, .combine_len = sizeof(msg.seek) | _IO_COMBINE_FLAG,
                 .whence = SEEK_END, .offset = 0},
        .read = read_header(1, _IO_XTYPE_NONE)
    };
    unsigned char reply = 0xa5;
    long rc = MsgSend(fd, &msg, sizeof(msg), &reply, sizeof(reply));
    int error = rc == -1 ? errno : 0;
    if (error == ENOSYS || error == ESPIPE)
        return skipped(error, "seek/read combination unsupported");
    return observed(rc == 0 && reply == 0xa5, rc, error, "expected seek to EOF before the read");
}

static struct result zero_read(int fd)
{
    struct _io_read msg = read_header(0, _IO_XTYPE_NONE);
    unsigned char reply = 0xa5;
    long rc = MsgSend(fd, &msg, sizeof(msg), &reply, sizeof(reply));
    int error = rc == -1 ? errno : 0;
    return observed(rc == 0 && reply == 0xa5, rc, error, "expected zero status and no reply bytes");
}

static struct result ocb_release(const char *path)
{
    const int iterations = 32;
    for (int i = 0; i < iterations; ++i) {
        int fd = open_target(path, O_RDONLY);
        if (fd == -1) {
            if (i == 0)
                return skipped(errno, "initial open failed");
            return observed(false, i, errno, "reopen failed after successful open/close");
        }
        if (close(fd) == -1)
            return observed(false, i, errno, "close failed");
    }
    return observed(true, iterations, 0, "completed sequential open/close cycles");
}

const struct check checks[] = {
    {"read-access", LIB "i/iofunc_read_verify.html",
     "The client didn't open the resource for read access.", read_access, O_WRONLY, false},
    {"write-access", LIB "i/iofunc_write_verify.html",
     "The client didn't open the resource for write access.", write_access, O_RDONLY, false},
    {"reply-bound", LIB "r/read.html",
     "required by POSIX to never be greater than nbytes", reply_bound, O_RDONLY, false},
    {"unknown-xtype", GUIDE "read_write_Unexpected_extended_types.html",
     "you should reply with ENOSYS.", unknown_type, O_RDONLY, false},
    {"positioned-eof", LIB "r/read.html",
     "If the starting position is at or after the end of file, read() returns zero.",
     positioned_eof, O_RDONLY, false},
    {"unknown-devctl", LIB "i/iofunc_devctl_default.html",
     "otherwise the call to devctl() will return ENOTTY.", unknown_control, O_RDONLY, true},
    {"position-preserved", LIB "p/pread.html",
     "Read from a file without moving the file pointer", position_preserved, O_RDONLY, false},
    {"combine-order", GUIDE "combine_CombineMsgHandling.html",
     "the library will call our io_lseek and io_read handlers for us in turn.",
     combine_order, O_RDONLY, false},
    {"zero-read", GUIDE "read_write_Sample_IO_READ.html",
     "as would be the case of a read of zero bytes", zero_read, O_RDONLY, false},
    {"ocb-release", LIB "i/iofunc_close_ocb_default.html",
     "releases the memory associated with it.", NULL, O_RDONLY, false}
};

const unsigned check_count = sizeof(checks) / sizeof(checks[0]);

struct result run_check(const struct check *check, const char *path, bool fixture)
{
    if (check->fixture_only && !fixture)
        return skipped(0, "command is reserved for the reference endpoint");
    if (check->run == NULL)
        return ocb_release(path);
    int fd = open_target(path, check->open_mode);
    if (fd == -1)
        return skipped(errno, "test descriptor open failed");
    struct result result = check->run(fd);
    if (close(fd) == -1 && result.verdict == PASS)
        return skipped(errno, "test descriptor close failed");
    return result;
}
