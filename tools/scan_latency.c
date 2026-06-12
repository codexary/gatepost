#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
static double now_us(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) {
        perror("clock_gettime");
        exit(1);
    }
    return (double)t.tv_sec * 1000000.0 + (double)t.tv_nsec / 1000.0;
}
static int order(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}
static double percentile(const double *x, size_t n, double p) {
    size_t i = (size_t)ceil(p * (double)n) - 1;
    return x[i < n ? i : n - 1];
}
/* Scan i sends ticket i, or with --shuffle TOTAL ticket (i * SHUFFLE_STEP) % TOTAL: a fixed
   permutation of the list, so successive scans land far apart in the sorted file as arrivals do. */
#define SHUFFLE_STEP 7919UL
static unsigned long gcd(unsigned long a, unsigned long b) {
    while (b) {
        unsigned long r = a % b;
        a = b;
        b = r;
    }
    return a;
}
int main(int argc, char **argv) {
    unsigned long total = 0;
    if (argc > 2 && strcmp(argv[1], "--shuffle") == 0) {
        char *end = NULL;
        errno = 0;
        total = strtoul(argv[2], &end, 10);
        if (errno || !end || *end || total == 0 || gcd(SHUFFLE_STEP, total) != 1) {
            fprintf(stderr, "scan_latency: --shuffle needs a ticket count coprime with %lu\n",
                    SHUFFLE_STEP);
            return 2;
        }
        argv[2] = argv[0];
        argv += 2;
        argc -= 2;
    }
    if (argc < 5 || argc > 6) {
        fprintf(stderr,
                "usage: scan_latency [--shuffle TOTAL] GATED TICKETS LOG N [inline|background]\n");
        return 2;
    }
    char *end = NULL;
    errno = 0;
    unsigned long count = strtoul(argv[4], &end, 10);
    if (errno || !end || *end || count == 0 || count > 1000000 || (total && count > total))
        return 2;
    double *latencies = calloc(count, sizeof *latencies);
    if (!latencies) {
        perror("calloc");
        return 1;
    }
    int input[2], output[2];
    if (pipe(input) || pipe(output)) {
        perror("pipe");
        return 1;
    }
    pid_t child = fork();
    if (child < 0) {
        perror("fork");
        return 1;
    }
    if (child == 0) {
        if (dup2(input[0], STDIN_FILENO) < 0 || dup2(output[1], STDOUT_FILENO) < 0)
            _exit(127);
        close(input[0]);
        close(input[1]);
        close(output[0]);
        close(output[1]);
        if (argc == 6)
            execl(argv[1], argv[1], argv[2], argv[3], argv[5], (char *)NULL);
        else
            execl(argv[1], argv[1], argv[2], argv[3], (char *)NULL);
        _exit(127);
    }
    close(input[0]);
    close(output[1]);
    FILE *to = fdopen(input[1], "w"), *from = fdopen(output[0], "r");
    if (!to || !from) {
        perror("fdopen");
        return 1;
    }
    char reply[32];
    for (unsigned long i = 0; i < count; ++i) {
        if (argc == 6 && i == count / 10 && kill(child, SIGHUP) != 0) {
            perror("kill");
            return 1;
        }
        double start = now_us();
        unsigned long ticket = total ? (i * SHUFFLE_STEP) % total : i;
        if (fprintf(to, "GP-%012lu\n", ticket) < 0 || fflush(to) != 0 ||
            !fgets(reply, sizeof reply, from)) {
            perror("scan exchange");
            return 1;
        }
        latencies[i] = now_us() - start;
        if (strcmp(reply, "ACCEPT\n") != 0) {
            fprintf(stderr, "unexpected reply: %s", reply);
            return 1;
        }
    }
    if (fclose(to) || fclose(from)) {
        perror("fclose");
        return 1;
    }
    int status;
    if (waitpid(child, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
        return 1;
    /* The first scan also waits for the gate to finish loading its list; with a sync mode, the scan
       sent right after SIGHUP also waits for the reload. */
    double first = latencies[0], reload = latencies[count / 10];
    qsort(latencies, count, sizeof *latencies, order);
    printf("n=%lu unit=us min=%.1f p50=%.1f p90=%.1f p95=%.1f p99=%.1f max=%.1f first=%.1f", count,
           latencies[0], percentile(latencies, count, .50), percentile(latencies, count, .90),
           percentile(latencies, count, .95), percentile(latencies, count, .99),
           latencies[count - 1], first);
    if (argc == 6)
        printf(" reload_scan=%.1f", reload);
    printf("\n");
    free(latencies);
    return 0;
}
