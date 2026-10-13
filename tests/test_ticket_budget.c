#define _POSIX_C_SOURCE 200809L
#include "tickets.h"
#include "unity.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

static void write_list(const char *path, int count, const char *ending) {
    FILE *file = fopen(path, "wb");
    TEST_ASSERT_NOT_NULL(file);
    for (int i = 0; i < count; ++i) {
        char barcode[GATE_BARCODE_MAX + 1];
        int written = snprintf(barcode, sizeof barcode, "GP-%0*d", GATE_BARCODE_MAX - 3, i);
        TEST_ASSERT_EQUAL_INT(GATE_BARCODE_MAX, written);
        TEST_ASSERT_EQUAL_INT(GATE_BARCODE_MAX, (int)fwrite(barcode, 1, GATE_BARCODE_MAX, file));
        TEST_ASSERT(fputs(ending, file) >= 0);
    }
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
}

static void crlf_arena_counts_all_allocated_bytes(void) {
    const char *old_path = "/tmp/gatepost-budget-crlf-old.txt";
    const char *new_path = "/tmp/gatepost-budget-crlf-new.txt";
    write_list(old_path, 4, "\r\n");
    write_list(new_path, 4, "\n");
    gate_store store = {0};
    TEST_ASSERT_EQUAL_INT(0, gate_store_load(&store, old_path));
    TEST_ASSERT_EQUAL_INT(4 * (GATE_BARCODE_MAX + 2) + 1, (int)store.arena_bytes);
    TEST_ASSERT(gate_store_load(&store, new_path) != 0);
    TEST_ASSERT_EQUAL_INT(EFBIG, errno);
    TEST_ASSERT_EQUAL_INT(4, (int)store.count);
    gate_store_free(&store);
    TEST_ASSERT_EQUAL_INT(0, remove(old_path));
    TEST_ASSERT_EQUAL_INT(0, remove(new_path));
}

/* An empty list still allocates one gate_ticket. With it counted, the 124-ticket list needs
   16 (old slot) + 1 (old arena) + 2108 + 1 (new arena) + 124 * 16 (new slots) = 4110 bytes,
   over the 4096-byte test budget; without it, 4094 would fit. */
static void empty_list_counts_its_slot(void) {
    const char *old_path = "/tmp/gatepost-budget-empty.txt";
    const char *new_path = "/tmp/gatepost-budget-after-empty.txt";
    FILE *file = fopen(old_path, "wb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
    file = fopen(new_path, "wb");
    TEST_ASSERT_NOT_NULL(file);
    for (int i = 0; i < 124; ++i) {
        char barcode[17];
        int written = snprintf(barcode, sizeof barcode, "GP-%013d", i);
        TEST_ASSERT_EQUAL_INT(16, written);
        TEST_ASSERT_EQUAL_INT(16, (int)fwrite(barcode, 1, 16, file));
        TEST_ASSERT(fputs("\n", file) >= 0);
    }
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
    gate_store store = {0};
    TEST_ASSERT_EQUAL_INT(0, gate_store_load(&store, old_path));
    TEST_ASSERT_EQUAL_INT(0, (int)store.count);
    TEST_ASSERT(gate_store_load(&store, new_path) != 0);
    TEST_ASSERT_EQUAL_INT(EFBIG, errno);
    TEST_ASSERT_EQUAL_INT(0, (int)store.count);
    TEST_ASSERT_EQUAL_INT(1, (int)store.capacity);
    gate_store_free(&store);
    TEST_ASSERT_EQUAL_INT(0, remove(old_path));
    TEST_ASSERT_EQUAL_INT(0, remove(new_path));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(crlf_arena_counts_all_allocated_bytes);
    RUN_TEST(empty_list_counts_its_slot);
    return UNITY_END();
}
