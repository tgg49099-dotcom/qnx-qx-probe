#ifndef QX_WITNESS_CHECKS_H
#define QX_WITNESS_CHECKS_H

#include <stdbool.h>

enum verdict { PASS, FAIL, SKIP };

struct result {
    enum verdict verdict;
    long long value;
    int error;
    const char *detail;
};

struct check {
    const char *id;
    const char *source;
    const char *quote;
    struct result (*run)(int fd);
    int open_mode;
    bool fixture_only;
};

extern const struct check checks[];
extern const unsigned check_count;
int open_target(const char *path, int mode);
struct result run_check(const struct check *check, const char *path, bool fixture);

#endif
