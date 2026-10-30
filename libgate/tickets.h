#ifndef GATE_TICKETS_H
#define GATE_TICKETS_H
#include <stdbool.h>
#include <stddef.h>
#define GATE_BARCODE_MAX 511
typedef struct {
    char *barcode;
    bool used;
} gate_ticket;
typedef struct {
    gate_ticket *items;
    size_t count;
    size_t capacity;
    char *arena;
    size_t arena_bytes;
} gate_store;
int gate_store_load(gate_store *store, const char *path);
int gate_store_load_bytes(gate_store *store, const char *bytes, size_t length);
void gate_store_free(gate_store *store);
gate_ticket *gate_store_find(gate_store *store, const char *barcode);
bool gate_store_use(gate_store *store, const char *barcode);
#endif
