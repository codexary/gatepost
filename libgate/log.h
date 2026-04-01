#ifndef GATEPOST_LOG_H
#define GATEPOST_LOG_H

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <time.h>

/* All daemon diagnostics use Unix microseconds and space-separated fields. */
static inline void gate_log(const char *level, const char *event, const char *fields, ...) {
    struct timespec now;
    long long time_us = clock_gettime(CLOCK_REALTIME, &now) == 0
                            ? (long long)now.tv_sec * 1000000 + now.tv_nsec / 1000
                            : 0;
    flockfile(stderr);
    (void)fprintf(stderr, "time=%lld level=%s event=%s", time_us, level, event);
    if (fields && *fields) {
        (void)fputc(' ', stderr);
        va_list args;
        va_start(args, fields);
        (void)vfprintf(stderr, fields, args);
        va_end(args);
    }
    (void)fputc('\n', stderr);
    funlockfile(stderr);
}

static inline void gate_log_errno(const char *operation) {
    int error = errno;
    gate_log("ERROR", "operation_failed", "operation=%s errno=%d", operation, error);
}

#endif
