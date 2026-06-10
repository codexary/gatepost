#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "mapped.h"
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define HEADER_SIZE 32U
#define RECORD_SIZE 128U
#define GATE_MAPPED_BUDGET ((size_t)128 * 1024 * 1024)
#define GATE_ANON_RESERVE ((size_t)64 * 1024 * 1024)

static int charge_budget(size_t *remaining, size_t bytes) {
    if (bytes > *remaining) {
        errno = EFBIG;
        return -1;
    }
    *remaining -= bytes;
    return 0;
}

static int check_budget(size_t length, size_t count, const gate_mapped *previous) {
    size_t remaining = GATE_MAPPED_BUDGET;
    /* File-backed read-only pages can be reclaimed. Bound virtual mapping size
       separately; charge only admission state and the reserve to held memory. */
    if (length > GATE_MAPPED_BUDGET) {
        errno = EFBIG;
        return -1;
    }
    if (charge_budget(&remaining, GATE_ANON_RESERVE) != 0)
        return -1;
    if (previous && previous->map &&
        (charge_budget(&remaining, (previous->count + 7) / 8 ? (previous->count + 7) / 8 : 1) !=
             0 ||
         (previous->slots &&
          charge_budget(&remaining, previous->slot_count * sizeof *previous->slots) != 0) ||
         (previous->keys &&
          charge_budget(&remaining, (previous->count ? previous->count : 1) * 32) != 0)))
        return -1;
    if (count > UINT32_MAX - 1 || count > GATE_MAPPED_BUDGET / RECORD_SIZE) {
        errno = EFBIG;
        return -1;
    }
    if (charge_budget(&remaining, (count + 7) / 8 ? (count + 7) / 8 : 1) != 0)
        return -1;
    size_t capacity = 1;
    while (capacity < count * 2)
        capacity *= 2;
    if (charge_budget(&remaining, capacity * sizeof(gate_index_slot)) != 0 ||
        charge_budget(&remaining, (count ? count : 1) * 32) != 0)
        return -1;
    return 0;
}

static uint32_t hash_key(const char *key) {
    uint32_t hash = 2166136261U;
    for (const unsigned char *p = (const unsigned char *)key; *p; ++p)
        hash = (hash ^ *p) * 16777619U;
    return hash;
}

static uint64_t read_le64(const unsigned char *p) {
    uint64_t n = 0;
    for (unsigned i = 0; i < 8; ++i)
        n |= (uint64_t)p[i] << (8 * i);
    return n;
}

int gate_mapped_open_for_reload(gate_mapped *store, const char *path, bool drop_cache,
                                const gate_mapped *previous) {
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return -1;
    unsigned char header[HEADER_SIZE];
    ssize_t got = pread(fd, header, sizeof header, 0);
    struct stat st;
    if (got < 0 || fstat(fd, &st) != 0) {
        int error = errno;
        close(fd);
        errno = error;
        return -1;
    }
    if (got != (ssize_t)sizeof header || memcmp(header, "GPST0001", 8) != 0 ||
        header[16] != RECORD_SIZE || header[17] != 0 || header[18] != 0 || header[19] != 0) {
        close(fd);
        errno = EINVAL;
        return -1;
    }
    uint64_t count = read_le64(header + 8);
    if (count > (SIZE_MAX - HEADER_SIZE) / RECORD_SIZE ||
        st.st_size != (off_t)(HEADER_SIZE + count * RECORD_SIZE)) {
        close(fd);
        errno = EINVAL;
        return -1;
    }
    size_t length = HEADER_SIZE + (size_t)count * RECORD_SIZE;
    if (check_budget(length, (size_t)count, previous) != 0) {
        (void)close(fd);
        return -1;
    }
    const unsigned char *map = mmap(NULL, length, PROT_READ, MAP_PRIVATE, fd, 0);
    if (map == MAP_FAILED) {
        (void)close(fd);
        return -1;
    }
    const char *previous_key = NULL;
    for (size_t i = 0; i < (size_t)count; ++i) {
        const char *key = (const char *)(map + HEADER_SIZE + i * RECORD_SIZE);
        if (!memchr(key, '\0', 32) || (previous_key && strcmp(previous_key, key) >= 0)) {
            (void)munmap((void *)map, length);
            (void)close(fd);
            errno = EINVAL;
            return -1;
        }
        previous_key = key;
    }
#ifdef POSIX_FADV_DONTNEED
    if (drop_cache) {
        /* posix_fadvise returns its error number and leaves errno alone. */
        int error;
        if (madvise((void *)map, length, MADV_DONTNEED) != 0)
            error = errno;
        else
            error = posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
        if (error != 0) {
            (void)munmap((void *)map, length);
            (void)close(fd);
            errno = error;
            return -1;
        }
    }
#else
    (void)drop_cache;
#endif
    if (close(fd) != 0) {
        (void)munmap((void *)map, length);
        return -1;
    }
    unsigned char *used = calloc(((size_t)count + 7) / 8 ? ((size_t)count + 7) / 8 : 1, 1);
    if (!used) {
        munmap((void *)map, length);
        return -1;
    }
    *store = (gate_mapped){.map = map, .length = length, .count = (size_t)count, .used = used};
    return 0;
}

int gate_mapped_open(gate_mapped *store, const char *path, bool drop_cache) {
    return gate_mapped_open_for_reload(store, path, drop_cache, NULL);
}

void gate_mapped_close(gate_mapped *store) {
    if (store->map) {
        /* This is advisory, but avoids retaining old file-backed pages after
           the replacement has become the active store. */
        (void)madvise((void *)store->map, store->length, MADV_DONTNEED);
        (void)munmap((void *)store->map, store->length);
    }
    free(store->used);
    free(store->slots);
    free(store->keys);
    *store = (gate_mapped){0};
}

void gate_mapped_carry_used(gate_mapped *next, const gate_mapped *previous) {
    size_t old_index = 0, new_index = 0;
    while (old_index < previous->count && new_index < next->count) {
        const char *old_key = (const char *)(previous->map + HEADER_SIZE + old_index * RECORD_SIZE);
        const char *new_key = (const char *)(next->map + HEADER_SIZE + new_index * RECORD_SIZE);
        int order = strcmp(old_key, new_key);
        if (order == 0) {
            unsigned char bit = (unsigned char)(1U << (old_index % 8));
            if (previous->used[old_index / 8] & bit)
                next->used[new_index / 8] |= (unsigned char)(1U << (new_index % 8));
            ++old_index;
            ++new_index;
        } else if (order < 0)
            ++old_index;
        else
            ++new_index;
    }
}

static size_t indexed_find(const gate_mapped *store, const char *barcode);

bool gate_mapped_contains(const gate_mapped *store, const char *barcode) {
    if (strlen(barcode) >= 32)
        return false;
    if (store->slots)
        return indexed_find(store, barcode) != SIZE_MAX;
    size_t low = 0, high = store->count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        const char *key = (const char *)(store->map + HEADER_SIZE + middle * RECORD_SIZE);
        int order = strcmp(key, barcode);
        if (order == 0)
            return true;
        if (order < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return false;
}

int gate_mapped_build_index(gate_mapped *store) {
    if (store->count > UINT32_MAX - 1 || store->count > SIZE_MAX / 2)
        return -1;
    size_t capacity = 1;
    while (capacity < store->count * 2)
        capacity *= 2;
    gate_index_slot *slots = calloc(capacity, sizeof *slots);
    char *keys = calloc(store->count ? store->count : 1, 32);
    if (!slots || !keys) {
        free(slots);
        free(keys);
        return -1;
    }
    for (size_t i = 0; i < store->count; ++i) {
        const char *key = (const char *)(store->map + HEADER_SIZE + i * RECORD_SIZE);
        size_t length = strnlen(key, 32);
        if (length == 32) {
            free(slots);
            free(keys);
            return -1;
        }
        memcpy(keys + i * 32, key, length + 1);
        uint32_t hash = hash_key(key);
        size_t slot_number = hash & (capacity - 1);
        while (slots[slot_number].index_plus_one)
            slot_number = (slot_number + 1) & (capacity - 1);
        slots[slot_number] = (gate_index_slot){hash, (uint32_t)i + 1};
    }
    free(store->slots);
    free(store->keys);
    store->slots = slots;
    store->keys = keys;
    store->slot_count = capacity;
    return 0;
}

static size_t indexed_find(const gate_mapped *store, const char *barcode) {
    uint32_t hash = hash_key(barcode);
    size_t position = hash & (store->slot_count - 1);
    while (store->slots[position].index_plus_one) {
        gate_index_slot entry = store->slots[position];
        size_t index = entry.index_plus_one - 1;
        if (entry.hash == hash && strcmp(store->keys + index * 32, barcode) == 0)
            return index;
        position = (position + 1) & (store->slot_count - 1);
    }
    return SIZE_MAX;
}

bool gate_mapped_use(gate_mapped *store, const char *barcode) {
    if (strlen(barcode) >= 32)
        return false;
    if (store->slots) {
        size_t index = indexed_find(store, barcode);
        if (index == SIZE_MAX)
            return false;
        unsigned char bit = (unsigned char)(1U << (index % 8));
        if (store->used[index / 8] & bit)
            return false;
        store->used[index / 8] |= bit;
        return true;
    }
    size_t low = 0, high = store->count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        const char *key = (const char *)(store->map + HEADER_SIZE + middle * RECORD_SIZE);
        int order = strcmp(key, barcode);
        if (order == 0) {
            unsigned char bit = (unsigned char)(1U << (middle % 8));
            if (store->used[middle / 8] & bit)
                return false;
            store->used[middle / 8] |= bit;
            return true;
        }
        if (order < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return false;
}

uint64_t gate_mapped_scan(const gate_mapped *store, size_t stride) {
    uint64_t sum = 0;
    for (size_t i = 0; i < store->count; i += stride)
        sum += store->map[HEADER_SIZE + i * RECORD_SIZE];
    return sum;
}
