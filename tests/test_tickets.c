#include "tickets.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    const char *path = "/tmp/gatepost-test-tickets.txt";
    FILE *f = fopen(path, "w");
    assert(f);
    assert(fputs("GP-000000000000\n", f) >= 0);
    assert(fclose(f) == 0);
    gate_store store = {0};
    assert(gate_store_load(&store, path) == 0);
    assert(gate_store_use(&store, "GP-000000000000"));
    assert(!gate_store_use(&store, "GP-000000000000"));
    assert(!gate_store_use(&store, "GP-GATE3-UNKNOWN"));
    gate_store_free(&store);
    assert(remove(path) == 0);
    return 0;
}
