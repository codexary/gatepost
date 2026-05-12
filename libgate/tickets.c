#include "tickets.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int ticket_order(const void *left, const void *right) {
    const gate_ticket *a = left, *b = right;
    return strcmp(a->barcode, b->barcode);
}

void gate_store_free(gate_store *store) {
    for (size_t i = 0; i < store->count; ++i)
        free(store->items[i].barcode);
    free(store->items);
    *store = (gate_store){0};
}

int gate_store_load(gate_store *store, const char *path) {
    FILE *file = fopen(path, "r");
    if (!file)
        return -1;
    gate_store next = {0};
    bool sorted = true;
    char line[256];
    while (fgets(line, sizeof line, file)) {
        size_t length = strcspn(line, "\r\n");
        if (length == 0 || length > GATE_BARCODE_MAX || (line[length] == '\0' && !feof(file))) {
            errno = EINVAL;
            gate_store_free(&next);
            fclose(file);
            return -1;
        }
        line[length] = '\0';
        if (next.count == next.capacity) {
            size_t capacity = next.capacity ? next.capacity * 2 : 16;
            gate_ticket *items = realloc(next.items, capacity * sizeof *items);
            if (!items) {
                gate_store_free(&next);
                fclose(file);
                return -1;
            }
            next.items = items;
            next.capacity = capacity;
        }
        gate_ticket *ticket = &next.items[next.count++];
        ticket->barcode = malloc(length + 1);
        if (!ticket->barcode) {
            gate_store_free(&next);
            fclose(file);
            return -1;
        }
        memcpy(ticket->barcode, line, length + 1);
        if (next.count > 1 && strcmp(next.items[next.count - 2].barcode, line) > 0)
            sorted = false;
        gate_ticket *previous = gate_store_find(store, line);
        ticket->used = previous ? previous->used : false;
    }
    int read_error = ferror(file);
    int close_error = fclose(file);
    if (read_error || close_error != 0) {
        gate_store_free(&next);
        return -1;
    }
    if (!sorted)
        qsort(next.items, next.count, sizeof *next.items, ticket_order);
    for (size_t i = 1; i < next.count; ++i) {
        if (strcmp(next.items[i - 1].barcode, next.items[i].barcode) == 0) {
            errno = EINVAL;
            gate_store_free(&next);
            return -1;
        }
    }
    gate_store_free(store);
    *store = next;
    return 0;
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
