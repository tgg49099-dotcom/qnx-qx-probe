#include "checks.h"
#include "protocol.h"

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

#ifndef QX_SOURCE_SHA256
#define QX_SOURCE_SHA256 ""
#endif

enum { EXIT_VIOLATION = 1, EXIT_SETUP = 2, EXIT_INCOMPLETE = 3 };

static void timed_out(int signal_number)
{
    (void)signal_number;
    _Exit(EXIT_SETUP);
}

int main(int argc, char **argv)
{
    bool json = false;
    bool receipt = false;
    bool override = false;
    const char *path = NULL;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--json") == 0)
            json = true;
        else if (strcmp(argv[i], "--receipt") == 0)
            receipt = json = true;
        else if (strcmp(argv[i], "--i-know") == 0)
            override = true;
        else if (argv[i][0] != '/' || path != NULL) {
            fputs("Usage: qx-witness [--json|--receipt] [--i-know] /absolute/path\n", stderr);
            return EXIT_SETUP;
        } else
            path = argv[i];
    }
    if (path == NULL) {
        fputs("Usage: qx-witness [--json|--receipt] [--i-know] /absolute/path\n", stderr);
        return EXIT_SETUP;
    }
    bool fixture = strcmp(path, QX_REF_PATH) == 0;
    if (!fixture && !override) {
        fputs("Path is outside the allowlist. Use --i-know on a disposable target.\n", stderr);
        return EXIT_SETUP;
    }
    struct sigaction action = {.sa_handler = timed_out};
    if (sigemptyset(&action.sa_mask) == -1 || sigaction(SIGALRM, &action, NULL) == -1) {
        perror("SIGALRM");
        return EXIT_SETUP;
    }
    alarm(10);
    int fd = open_target(path, O_RDONLY);
    if (fd == -1) {
        perror("initial open");
        return EXIT_SETUP;
    }
    if (close(fd) == -1) {
        perror("initial close");
        return EXIT_SETUP;
    }

    if (receipt) {
        struct utsname target;
        time_t now = time(NULL);
        struct tm utc;
        char timestamp[32];
        if (uname(&target) == -1 || now == (time_t)-1 ||
            gmtime_r(&now, &utc) == NULL ||
            strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &utc) == 0)
            return EXIT_SETUP;
        printf("QX_RECEIPT %s %s %s %s %s %s\n", target.sysname, target.release,
               target.machine, timestamp, QX_SOURCE_SHA256, path);
    }

    bool failures = false;
    bool skips = false;
    if (json)
        puts("{\"version\":1,\"checks\":[");
    for (unsigned i = 0; i < check_count; ++i) {
        const struct check *check = &checks[i];
        struct result result = run_check(check, path, fixture);
        static const char *const labels[] = {"PASS", "FAIL", "SKIP"};
        const char *label = labels[result.verdict];
        failures |= result.verdict == FAIL;
        skips |= result.verdict == SKIP;
        /* All strings in this schema come from fixed ASCII literals. */
        if (json) {
            printf("%s{\"id\":\"%s\",\"verdict\":\"%s\",\"value\":%lld,\"errno\":%d,"
                   "\"detail\":\"%s\",\"quote\":\"%s\",\"source\":\"%s\"}",
                   i ? ",\n" : "", check->id, label, result.value, result.error,
                   result.detail, check->quote, check->source);
        } else {
            printf("%s %s (value=%lld errno=%d) %s\n  \"%s\"\n  %s\n",
                   label, check->id, result.value, result.error, result.detail,
                   check->quote, check->source);
        }
    }
    int status = failures ? EXIT_VIOLATION : skips ? EXIT_INCOMPLETE : 0;
    if (json)
        printf("\n],\"exit\":%d}\n", status);
    alarm(0);
    return status;
}
