#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "mapped.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <time.h>

static double elapsed_ms(struct timespec a, struct timespec b) {
    return (double)(b.tv_sec - a.tv_sec) * 1000.0 + (double)(b.tv_nsec - a.tv_nsec) / 1000000.0;
}

static int sample(const gate_mapped *store, const char *phase, size_t stride) {
    struct rusage before, after;
    struct timespec start, end;
    if (getrusage(RUSAGE_SELF, &before) != 0 || clock_gettime(CLOCK_MONOTONIC, &start) != 0)
        return -1;
    uint64_t sum = gate_mapped_scan(store, stride);
    if (clock_gettime(CLOCK_MONOTONIC, &end) != 0 || getrusage(RUSAGE_SELF, &after) != 0)
        return -1;
    printf("%s,%.3f,%ld,%ld,%" PRIu64 "\n", phase, elapsed_ms(start, end),
           after.ru_minflt - before.ru_minflt, after.ru_majflt - before.ru_majflt, sum);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: page_faults FILE drop|keep\n");
        return 2;
    }
    gate_mapped store = {0};
    if (gate_mapped_open(&store, argv[1], argv[2][0] == 'd') != 0) {
        perror("mapped file");
        return 1;
    }
    printf("phase,ms,minor,major,checksum\n");
    int failed = 0;
    if (madvise((void *)store.map, store.length, MADV_RANDOM) != 0 ||
        sample(&store, "cold_sparse", 256) != 0 || sample(&store, "steady_sparse", 256) != 0 ||
        madvise((void *)store.map, store.length, MADV_SEQUENTIAL) != 0 ||
        sample(&store, "full_scan", 1) != 0)
        failed = 1;
    for (int pass = 0; !failed && pass < 5; ++pass)
        if (sample(&store, "steady_full", 1) != 0)
            failed = 1;
    gate_mapped_close(&store);
    return failed;
}
