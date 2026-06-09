#ifndef GATE_MAPPED_H
#define GATE_MAPPED_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {
    uint32_t hash;
    uint32_t index_plus_one;
} gate_index_slot;
typedef struct {
    const unsigned char *map;
    size_t length;
    size_t count;
    unsigned char *used;
    gate_index_slot *slots;
    char *keys;
    size_t slot_count;
} gate_mapped;
int gate_mapped_open(gate_mapped *store, const char *path, bool drop_cache);
int gate_mapped_open_for_reload(gate_mapped *store, const char *path, bool drop_cache,
                                const gate_mapped *previous);
int gate_mapped_build_index(gate_mapped *store);
void gate_mapped_close(gate_mapped *store);
void gate_mapped_carry_used(gate_mapped *next, const gate_mapped *previous);
bool gate_mapped_contains(const gate_mapped *store, const char *barcode);
bool gate_mapped_use(gate_mapped *store, const char *barcode);
uint64_t gate_mapped_scan(const gate_mapped *store, size_t stride);
#endif
