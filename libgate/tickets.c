#define _POSIX_C_SOURCE 200809L
#include "tickets.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int ticket_order(const void *left, const void *right) {
    const gate_ticket *a = left, *b = right;
    return strcmp(a->barcode, b->barcode);
}

void gate_store_free(gate_store *store) {
    free(store->arena);
    free(store->items);
    *store = (gate_store){0};
}

#ifndef GATE_STORE_BUDGET
#define GATE_STORE_BUDGET ((size_t)128 * 1024 * 1024)
#endif

/* Parse a list in DATA (BYTES bytes plus room for a terminator), which this function owns and
   frees on failure. OLD_BYTES is the current store's memory, already checked against the budget. */
static int load_owned(gate_store *store, char *data, size_t bytes, size_t old_bytes) {
    data[bytes] = '\0';
    size_t count = 0;
    for (size_t start = 0; start < bytes;) {
        size_t end = start;
        while (end < bytes && data[end] != '\n')
            ++end;
        size_t length = end - start;
        if (length && data[start + length - 1] == '\r')
            --length;
        if (!length || length > GATE_BARCODE_MAX || memchr(data + start, '\0', length)) {
            free(data);
            errno = EINVAL;
            return -1;
        }
        ++count;
        start = end < bytes ? end + 1 : bytes;
    }
    size_t slots = count ? count : 1;
    if (slots > (GATE_STORE_BUDGET - old_bytes - bytes - 1) / sizeof(gate_ticket)) {
        free(data);
        errno = EFBIG;
        return -1;
    }
    gate_store next = {.arena = data, .arena_bytes = bytes + 1, .capacity = slots};
    bool sorted = true;
    next.items = calloc(slots, sizeof *next.items);
    if (!next.items) {
        free(data);
        return -1;
    }
    for (size_t start = 0; start < bytes;) {
        size_t end = start;
        while (end < bytes && data[end] != '\n')
            ++end;
        size_t length = end - start;
        if (length && data[start + length - 1] == '\r')
            --length;
        data[start + length] = '\0';
        gate_ticket *ticket = &next.items[next.count++];
        ticket->barcode = data + start;
        if (next.count > 1 && strcmp(next.items[next.count - 2].barcode, ticket->barcode) > 0)
            sorted = false;
        gate_ticket *previous = gate_store_find(store, ticket->barcode);
        ticket->used = previous ? previous->used : false;
        start = end < bytes ? end + 1 : bytes;
    }
    if (!sorted)
        qsort(next.items, next.count, sizeof *next.items, ticket_order);
    for (size_t i = 1; i < next.count; ++i) {
        if (strcmp(next.items[i - 1].barcode, next.items[i].barcode) == 0) {
            gate_store_free(&next);
            errno = EINVAL;
            return -1;
        }
    }
    gate_store_free(store);
    *store = next;
    return 0;
}

int gate_store_load(gate_store *store, const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file)
        return -1;
    struct stat before, after;
    int fd = fileno(file);
    if (fd < 0 || fstat(fd, &before) != 0 || !S_ISREG(before.st_mode) || before.st_size < 0) {
        fclose(file);
        errno = EINVAL;
        return -1;
    }
    size_t old_bytes = store->capacity * sizeof *store->items;
    if (store->arena_bytes > GATE_STORE_BUDGET - old_bytes) {
        fclose(file);
        errno = EFBIG;
        return -1;
    }
    old_bytes += store->arena_bytes;
    if ((uintmax_t)before.st_size >= GATE_STORE_BUDGET ||
        old_bytes > GATE_STORE_BUDGET - (size_t)before.st_size - 1) {
        fclose(file);
        errno = EFBIG;
        return -1;
    }
    size_t bytes = (size_t)before.st_size;
    char *data = malloc(bytes + 1);
    if (!data) {
        fclose(file);
        return -1;
    }
    size_t read_bytes = fread(data, 1, bytes, file);
    int extra = fgetc(file);
    int read_error = ferror(file);
    int stat_error = fstat(fd, &after);
    int close_error = fclose(file);
    if (read_bytes != bytes || extra != EOF || read_error || stat_error || close_error ||
        before.st_size != after.st_size || before.st_mtim.tv_sec != after.st_mtim.tv_sec ||
        before.st_mtim.tv_nsec != after.st_mtim.tv_nsec) {
        free(data);
        errno = EAGAIN;
        return -1;
    }
    return load_owned(store, data, bytes, old_bytes);
}

int gate_store_load_bytes(gate_store *store, const char *source, size_t bytes) {
    size_t old_bytes = store->capacity * sizeof *store->items;
    if (store->arena_bytes > GATE_STORE_BUDGET - old_bytes) {
        errno = EFBIG;
        return -1;
    }
    old_bytes += store->arena_bytes;
    if (bytes >= GATE_STORE_BUDGET || old_bytes > GATE_STORE_BUDGET - bytes - 1) {
        errno = EFBIG;
        return -1;
    }
    char *data = malloc(bytes + 1);
    if (!data)
        return -1;
    memcpy(data, source, bytes);
    return load_owned(store, data, bytes, old_bytes);
}

gate_ticket *gate_store_find(gate_store *store, const char *barcode) {
    size_t low = 0, high = store->count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        int comparison = strcmp(store->items[middle].barcode, barcode);
        if (comparison == 0)
            return &store->items[middle];
        if (comparison < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return NULL;
}

bool gate_store_use(gate_store *store, const char *barcode) {
    gate_ticket *ticket = gate_store_find(store, barcode);
    if (!ticket || ticket->used)
        return false;
    ticket->used = true;
    return true;
}
