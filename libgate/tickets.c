#include "tickets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void gate_store_free(gate_store *store) {
    free(store->items);
    *store = (gate_store){0};
}

int gate_store_load(gate_store *store, const char *path) {
    FILE *file = fopen(path, "r");
    if (!file)
        return -1;
    gate_store next = {0};
    char line[256];
    while (fgets(line, sizeof line, file)) {
        size_t length = strcspn(line, "\r\n");
        if (length == 0 || length > GATE_BARCODE_MAX || (line[length] == '\0' && !feof(file))) {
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
        memcpy(ticket->barcode, line, length + 1);
        gate_ticket *previous = gate_store_find(store, line);
        ticket->used = previous ? previous->used : false;
    }
    int read_error = ferror(file);
    int close_error = fclose(file);
    if (read_error || close_error != 0) {
        gate_store_free(&next);
        return -1;
    }
    gate_store_free(store);
    *store = next;
    return 0;
}

gate_ticket *gate_store_find(gate_store *store, const char *barcode) {
    for (size_t i = 0; i < store->count; ++i)
        if (strcmp(store->items[i].barcode, barcode) == 0)
            return &store->items[i];
    return NULL;
}

bool gate_store_use(gate_store *store, const char *barcode) {
    gate_ticket *ticket = gate_store_find(store, barcode);
    if (!ticket || ticket->used)
        return false;
    ticket->used = true;
    return true;
}
