#define _POSIX_C_SOURCE 200809L
#include "mapped.h"
#include "tickets.h"
#include "unity.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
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
static void barcode_length_boundary(void) {
    const char *path = "/tmp/gatepost-barcode-boundary.txt";
    const char *endings[] = {"\n", "\r\n", ""};
    char barcode[513];
    memset(barcode, 'X', 511);
    barcode[511] = '\0';
    for (size_t i = 0; i < sizeof endings / sizeof endings[0]; ++i) {
        FILE *file = fopen(path, "wb");
        TEST_ASSERT_NOT_NULL(file);
        TEST_ASSERT(fprintf(file, "%s%s", barcode, endings[i]) > 0);
        TEST_ASSERT_EQUAL_INT(0, fclose(file));
        gate_store store = {0};
        TEST_ASSERT_EQUAL_INT(0, gate_store_load(&store, path));
        TEST_ASSERT_EQUAL_INT(1, (int)store.count);
        TEST_ASSERT_NOT_NULL(gate_store_find(&store, barcode));
        TEST_ASSERT(gate_store_use(&store, barcode));

        file = fopen(path, "wb");
        TEST_ASSERT_NOT_NULL(file);
        TEST_ASSERT(fprintf(file, "%sX%s", barcode, endings[i]) > 0);
        TEST_ASSERT_EQUAL_INT(0, fclose(file));
        TEST_ASSERT(gate_store_load(&store, path) != 0);
        TEST_ASSERT_EQUAL_INT(EINVAL, errno);
        TEST_ASSERT_EQUAL_INT(1, (int)store.count);
        TEST_ASSERT(gate_store_find(&store, barcode)->used);
        gate_store_free(&store);
    }
    TEST_ASSERT_EQUAL_INT(0, remove(path));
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
static void unsorted_reindex(void) {
    const char *path = "/tmp/gatepost-unsorted-tickets.txt";
    FILE *f = fopen(path, "w");
    TEST_ASSERT(f);
    TEST_ASSERT(fputs("GP-Z\nGP-A\nGP-M\n", f) >= 0);
    TEST_ASSERT(fclose(f) == 0);
    gate_store store = {0};
    TEST_ASSERT(gate_store_load(&store, path) == 0);
    TEST_ASSERT(gate_store_find(&store, "GP-A"));
    TEST_ASSERT(gate_store_find(&store, "GP-M"));
    TEST_ASSERT(gate_store_find(&store, "GP-Z"));
    TEST_ASSERT(gate_store_use(&store, "GP-M"));
    TEST_ASSERT(gate_store_load(&store, path) == 0);
    TEST_ASSERT(!gate_store_use(&store, "GP-M"));
    gate_store_free(&store);
    TEST_ASSERT(remove(path) == 0);
}
static void budget_rejects_oversize_file(void) {
    const char *path = "/tmp/gatepost-oversize-tickets.txt";
    FILE *file = fopen(path, "wb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT(0, ftruncate(fileno(file), 128L * 1024L * 1024L));
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
    gate_store store = {0};
    TEST_ASSERT(gate_store_load(&store, path) != 0);
    TEST_ASSERT_EQUAL_INT(EFBIG, errno);
    gate_store_free(&store);
    TEST_ASSERT_EQUAL_INT(0, remove(path));
}
static void reload_preserves_admission(void) {
    const char *path = "/tmp/gatepost-reload-tickets.txt";
    FILE *file = fopen(path, "wb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT(fputs("GP-000000000000\n", file) >= 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
    gate_store store = {0};
    TEST_ASSERT_EQUAL_INT(0, gate_store_load(&store, path));
    TEST_ASSERT(gate_store_use(&store, "GP-000000000000"));
    TEST_ASSERT_EQUAL_INT(0, gate_store_load(&store, path));
    TEST_ASSERT(!gate_store_use(&store, "GP-000000000000"));
    gate_store_free(&store);
    TEST_ASSERT_EQUAL_INT(0, remove(path));
}
static void sorted_and_duplicate_lists(void) {
    const char *path = "/tmp/gatepost-sorted-tickets.txt";
    FILE *file = fopen(path, "w");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT(fputs("GP-A\nGP-M\nGP-Z\n", file) >= 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
    gate_store store = {0};
    TEST_ASSERT_EQUAL_INT(0, gate_store_load(&store, path));
    TEST_ASSERT_EQUAL_STRING("GP-A", store.items[0].barcode);
    TEST_ASSERT_EQUAL_STRING("GP-Z", store.items[2].barcode);
    file = fopen(path, "w");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT(fputs("GP-Z\nGP-A\nGP-A\n", file) >= 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
    TEST_ASSERT(gate_store_load(&store, path) != 0);
    TEST_ASSERT_EQUAL_INT(3, (int)store.count);
    TEST_ASSERT_NOT_NULL(gate_store_find(&store, "GP-M"));
    gate_store_free(&store);
    TEST_ASSERT_EQUAL_INT(0, remove(path));
}
static void mapped_lookup(void) {
    const char *path = "/tmp/gatepost-test-mapped.gpb";
    FILE *f = fopen(path, "wb");
    TEST_ASSERT(f);
    unsigned char header[32] = {'G', 'P', 'S', 'T', '0', '0', '0', '1', 2,
                                0,   0,   0,   0,   0,   0,   0,   128};
    unsigned char first[128] = "GP-A", second[128] = "GP-Z";
    TEST_ASSERT(fwrite(header, 1, sizeof header, f) == sizeof header);
    TEST_ASSERT(fwrite(first, 1, sizeof first, f) == sizeof first);
    TEST_ASSERT(fwrite(second, 1, sizeof second, f) == sizeof second);
    TEST_ASSERT(fclose(f) == 0);
    gate_mapped mapped = {0};
    TEST_ASSERT(gate_mapped_open(&mapped, path, false) == 0);
    TEST_ASSERT(mapped.count == 2);
    TEST_ASSERT(gate_mapped_use(&mapped, "GP-Z"));
    TEST_ASSERT(!gate_mapped_use(&mapped, "GP-Z"));
    TEST_ASSERT(gate_mapped_use(&mapped, "GP-A"));
    TEST_ASSERT(!gate_mapped_use(&mapped, "GP-X"));
    gate_mapped_close(&mapped);
    TEST_ASSERT(remove(path) == 0);
}
static void mapped_rejects_bad_records(void) {
    const char *path = "/tmp/gatepost-bad-mapped.gpb";
    unsigned char header[32] = {'G', 'P', 'S', 'T', '0', '0', '0', '1', 2,
                                0,   0,   0,   0,   0,   0,   0,   128};
    unsigned char first[128] = "GP-Z", second[128] = "GP-A";
    FILE *file = fopen(path, "wb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_UINT(sizeof header, fwrite(header, 1, sizeof header, file));
    TEST_ASSERT_EQUAL_UINT(sizeof first, fwrite(first, 1, sizeof first, file));
    TEST_ASSERT_EQUAL_UINT(sizeof second, fwrite(second, 1, sizeof second, file));
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
    gate_mapped mapped = {0};
    TEST_ASSERT(gate_mapped_open(&mapped, path, false) != 0);
    TEST_ASSERT_EQUAL_INT(EINVAL, errno);
    gate_mapped_close(&mapped);
    memset(first, 'X', 32);
    memset(second, 0, 32);
    memcpy(second, "GP-Z", 5);
    file = fopen(path, "wb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_UINT(sizeof header, fwrite(header, 1, sizeof header, file));
    TEST_ASSERT_EQUAL_UINT(sizeof first, fwrite(first, 1, sizeof first, file));
    TEST_ASSERT_EQUAL_UINT(sizeof second, fwrite(second, 1, sizeof second, file));
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
    TEST_ASSERT(gate_mapped_open(&mapped, path, false) != 0);
    TEST_ASSERT_EQUAL_INT(EINVAL, errno);
    gate_mapped_close(&mapped);
    TEST_ASSERT_EQUAL_INT(0, remove(path));
}
int main(void) {
    UNITY_BEGIN();
    RUN_TEST(ticket_flow);
    RUN_TEST(barcode_length_boundary);
    RUN_TEST(read_error_closes_file);
    RUN_TEST(unsorted_reindex);
    RUN_TEST(budget_rejects_oversize_file);
    RUN_TEST(reload_preserves_admission);
    RUN_TEST(sorted_and_duplicate_lists);
    RUN_TEST(mapped_lookup);
    RUN_TEST(mapped_rejects_bad_records);
    return UNITY_END();
}
