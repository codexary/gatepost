#define _POSIX_C_SOURCE 200809L
#include "tickets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif

static long rss_kb(void) {
    FILE *f = fopen("/proc/self/status", "r");
    if (!f)
        return -1;
    char line[256];
    long value = -1;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "VmRSS: %ld kB", &value) == 1)
            break;
    }
    if (fclose(f) != 0)
        return -1;
    return value;
}

static int write_list(const char *path, size_t count) {
    FILE *f = fopen(path, "w");
    if (!f)
        return -1;
    int failed = 0;
    for (size_t i = 0; i < count; ++i)
        if (fprintf(f, "GP-%012zu\n", i) < 0) {
            failed = 1;
            break;
        }
    if (fclose(f) != 0)
        failed = 1;
    return failed ? -1 : 0;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: memory_churn CYCLES MAX_TICKETS\n");
        return 2;
    }
    unsigned long cycles = strtoul(argv[1], NULL, 10);
    unsigned long maximum = strtoul(argv[2], NULL, 10);
    if (!cycles || maximum < 3 || maximum > 500000)
        return 2;
    char path[] = "/tmp/gatepost-churn-XXXXXX";
    int fd = mkstemp(path);
    if (fd < 0 || close(fd) != 0)
        return 1;
    gate_store store = {0};
    printf("cycle,count,rss_kb,arena_kb,used_kb,free_kb\n");
    int failed = 0;
    for (unsigned long cycle = 0; cycle < cycles; ++cycle) {
        size_t count = cycle % 3 == 0 ? maximum : cycle % 3 == 1 ? maximum / 3 : maximum * 2 / 3;
        if (write_list(path, count) != 0 || gate_store_load(&store, path) != 0) {
            failed = 1;
            break;
        }
        long arena = -1, used = -1, free_bytes = -1;
#ifdef __GLIBC__
        struct mallinfo2 info = mallinfo2();
        arena = (long)info.arena / 1024;
        used = (long)info.uordblks / 1024;
        free_bytes = (long)info.fordblks / 1024;
#endif
        printf("%lu,%zu,%ld,%ld,%ld,%ld\n", cycle, count, rss_kb(), arena, used, free_bytes);
    }
    gate_store_free(&store);
    if (remove(path) != 0)
        failed = 1;
    return failed;
}
