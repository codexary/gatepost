#include "tickets.h"
#include "unity.h"
#include <dirent.h>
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
static int open_descriptor_count(void) {
    DIR *directory = opendir("/proc/self/fd");
    TEST_ASSERT_NOT_NULL(directory);
    int count = 0;
    while (readdir(directory))
        ++count;
    TEST_ASSERT_EQUAL_INT(0, closedir(directory));
    return count;
}
static void read_error_closes_file(void) {
    int before = open_descriptor_count();
    for (int i = 0; i < 20; ++i) {
        gate_store store = {0};
        TEST_ASSERT(gate_store_load(&store, "/proc/self/fd") != 0);
        gate_store_free(&store);
    }
    TEST_ASSERT_EQUAL_INT(before, open_descriptor_count());
}
int main(void) {
    UNITY_BEGIN();
    RUN_TEST(ticket_flow);
    RUN_TEST(read_error_closes_file);
    return UNITY_END();
}
