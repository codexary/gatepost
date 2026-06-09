#define _POSIX_C_SOURCE 200809L
#include "mapped.h"
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    uint32_t hash;
    uint32_t index_plus_one;
} slot;
typedef struct {
    slot *slots;
    char *keys;
    size_t capacity;
} index_table;

static uint32_t hash_key(const char *key) {
    uint32_t hash = 2166136261U;
    for (const unsigned char *p = (const unsigned char *)key; *p; ++p)
        hash = (hash ^ *p) * 16777619U;
    return hash;
}

static uint32_t random_next(uint32_t *state) {
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

static int index_build(index_table *table, const gate_mapped *map) {
    size_t capacity = 1;
    while (capacity < map->count * 2)
        capacity *= 2;
    table->slots = calloc(capacity, sizeof *table->slots);
    table->keys = calloc(map->count, 32);
    if (!table->slots || !table->keys)
        return -1;
    table->capacity = capacity;
    for (size_t i = 0; i < map->count; ++i) {
        const char *key = (const char *)(map->map + 32 + i * 128);
        if (strlen(key) >= 32)
            return -1;
        memcpy(table->keys + i * 32, key, strlen(key) + 1);
        uint32_t hash = hash_key(key);
        size_t slot_number = hash & (capacity - 1);
        while (table->slots[slot_number].index_plus_one)
            slot_number = (slot_number + 1) & (capacity - 1);
        table->slots[slot_number] = (slot){hash, (uint32_t)i + 1};
    }
    return 0;
}

/* Keep lookup bodies visible as separate functions in Cachegrind reports. */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
static int
array_find(const gate_mapped *map, const char *key) {
    size_t low = 0, high = map->count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        int order = strcmp((const char *)(map->map + 32 + middle * 128), key);
        if (order == 0)
            return (int)middle;
        if (order < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return -1;
}

#if defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
static int
hash_find(const index_table *table, const char *key) {
    uint32_t hash = hash_key(key);
    size_t position = hash & (table->capacity - 1);
    while (table->slots[position].index_plus_one) {
        slot entry = table->slots[position];
        size_t index = entry.index_plus_one - 1;
        if (entry.hash == hash && strcmp(table->keys + index * 32, key) == 0)
            return (int)index;
        position = (position + 1) & (table->capacity - 1);
    }
    return -1;
}

static int compare_double(const void *left, const void *right) {
    double a = *(const double *)left, b = *(const double *)right;
    return (a > b) - (a < b);
}

static double ns_between(struct timespec a, struct timespec b) {
    return (double)(b.tv_sec - a.tv_sec) * 1e9 + (double)(b.tv_nsec - a.tv_nsec);
}

static int run(const gate_mapped *map, const index_table *table, int hashed, size_t operations,
               size_t repetitions) {
    double *samples = calloc(repetitions, sizeof *samples);
    if (!samples)
        return -1;
    uint64_t checksum = 0;
    for (size_t rep = 0; rep <= repetitions; ++rep) {
        uint32_t seed = 0x47617465U;
        struct timespec start, end;
        if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
            free(samples);
            return -1;
        }
        for (size_t i = 0; i < operations; ++i) {
            unsigned value = random_next(&seed) % (unsigned)(map->count * 2);
            char key[32];
            if (snprintf(key, sizeof key, "GP-%012u", value) >= (int)sizeof key) {
                free(samples);
                return -1;
            }
            checksum += (uint64_t)((hashed ? hash_find(table, key) : array_find(map, key)) + 1);
        }
        if (clock_gettime(CLOCK_MONOTONIC, &end) != 0) {
            free(samples);
            return -1;
        }
        if (rep)
            samples[rep - 1] = ns_between(start, end) / (double)operations;
    }
    qsort(samples, repetitions, sizeof *samples, compare_double);
    printf("%s,operations=%zu,repetitions=%zu,p50_ns=%.1f,p95_ns=%.1f,p99_ns=%.1f,checksum=%" PRIu64
           "\n",
           hashed ? "hash" : "array", operations, repetitions, samples[repetitions / 2],
           samples[(repetitions * 95 - 1) / 100], samples[(repetitions * 99 - 1) / 100], checksum);
    free(samples);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 5) {
        fprintf(stderr, "usage: lookup_bench FILE array|hash OPERATIONS REPETITIONS\n");
        return 2;
    }
    size_t operations = strtoul(argv[3], NULL, 10), repetitions = strtoul(argv[4], NULL, 10);
    if (!operations || !repetitions || repetitions > 1000)
        return 2;
    gate_mapped map = {0};
    if (gate_mapped_open(&map, argv[1], false) != 0 || !map.count || map.count > UINT32_MAX / 2)
        return 1;
    int hashed = strcmp(argv[2], "hash") == 0;
    if (!hashed && strcmp(argv[2], "array") != 0)
        return 2;
    index_table table = {0};
    /* Build both structures in each mode so Cachegrind totals share setup cost. */
    if (index_build(&table, &map) != 0)
        return 1;
    int result = run(&map, &table, hashed, operations, repetitions);
    free(table.slots);
    free(table.keys);
    gate_mapped_close(&map);
    return result ? 1 : 0;
}
