#include "tickets.h"
#include "unity.h"
#include <stdio.h>
void setUp(void) {}
void tearDown(void) {}
static void ticket_flow(void) {
    const char *path = "/tmp/gatepost-test-tickets.txt";
    FILE *f = fopen(path, "w");
    TEST_ASSERT(f);
    TEST_ASSERT(fputs("GP-000000000000\n", f) >= 0);
    TEST_ASSERT(fclose(f) == 0);
    gate_store store = {0};
    TEST_ASSERT(gate_store_load(&store, path) == 0);
    TEST_ASSERT(gate_store_use(&store, "GP-000000000000"));
    TEST_ASSERT(!gate_store_use(&store, "GP-000000000000"));
    TEST_ASSERT(!gate_store_use(&store, "GP-GATE3-UNKNOWN"));
    gate_store_free(&store);
    TEST_ASSERT(remove(path) == 0);
}
int main(void) {
    UNITY_BEGIN();
    RUN_TEST(ticket_flow);
    return UNITY_END();
}
