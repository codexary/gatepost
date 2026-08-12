#include "protocol.h"
#include "unity.h"
#include <string.h>
void setUp(void) {}
void tearDown(void) {}
static void split_frame(void) {
    gate_message input = {.version = 2, .type = GATE_LOOKUP, .request_id = 42, .length = 3};
    memcpy(input.payload, "ABC", 3);
    unsigned char wire[GATE_WIRE_HEADER + GATE_WIRE_MAX];
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(0, gate_frame_encode(&input, wire, sizeof wire, &size));
    gate_frame_reader reader = {0};
    gate_message output = {0};
    for (size_t i = 0; i < size; ++i) {
        size_t consumed = 0;
        int result = gate_frame_feed(&reader, wire + i, 1, &consumed, &output);
        TEST_ASSERT_EQUAL_INT(i == size - 1 ? 1 : 0, result);
        TEST_ASSERT_EQUAL_UINT(1, consumed);
    }
    TEST_ASSERT_EQUAL_UINT(42, output.request_id);
    TEST_ASSERT_EQUAL_MEMORY("ABC", output.payload, 3);
}
int main(void) {
    UNITY_BEGIN();
    RUN_TEST(split_frame);
    return UNITY_END();
}
