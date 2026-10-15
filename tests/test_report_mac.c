#include "security.h"
#include "tickets.h"
#include "unity.h"
#include <string.h>

static const char report_id[] = "fedcba98765432100123456789abcdef";
static unsigned char key[crypto_auth_hmacsha256_KEYBYTES];
void setUp(void) {
    TEST_ASSERT(sodium_init() >= 0);
    for (size_t i = 0; i < sizeof key; ++i)
        key[i] = (unsigned char)i;
}
void tearDown(void) { sodium_memzero(key, sizeof key); }

static void fixed_scan_message(void) {
    const char message[] = "GS1|gate-7|18446744073709551615|GP1|season1|event7|ticket42|A1|abcd";
    unsigned char expected[crypto_auth_hmacsha256_BYTES], actual[crypto_auth_hmacsha256_BYTES];
    TEST_ASSERT_EQUAL_INT(0, crypto_auth_hmacsha256(expected, (const unsigned char *)message,
                                                    sizeof message - 1, key));
    TEST_ASSERT_EQUAL_INT(
        0, gate_scan_mac("gate-7", UINT64_MAX, "GP1|season1|event7|ticket42|A1|abcd", key, actual));
    TEST_ASSERT_EQUAL_MEMORY(expected, actual, sizeof actual);
}

static void fixed_report_message(void) {
    const char message[] = "GR1|gate-7|fedcba98765432100123456789abcdef|"
                           "GP1|season1|event7|ticket42|A1|abcd";
    unsigned char expected[crypto_auth_hmacsha256_BYTES], actual[crypto_auth_hmacsha256_BYTES];
    TEST_ASSERT_EQUAL_INT(0, crypto_auth_hmacsha256(expected, (const unsigned char *)message,
                                                    sizeof message - 1, key));
    TEST_ASSERT_EQUAL_INT(0, gate_report_mac("gate-7", report_id,
                                             "GP1|season1|event7|ticket42|A1|abcd", key, actual));
    TEST_ASSERT_EQUAL_MEMORY(expected, actual, sizeof actual);
}

static void invalid_fields(void) {
    char long_gate[65], long_barcode[GATE_BARCODE_MAX + 2];
    memset(long_gate, 'g', sizeof long_gate - 1);
    long_gate[sizeof long_gate - 1] = 0;
    memset(long_barcode, 'b', sizeof long_barcode - 1);
    long_barcode[sizeof long_barcode - 1] = 0;
    const char *gates[] = {NULL, "", long_gate, "a|b", "a b", "../a", "\x80"};
    const char *barcodes[] = {NULL,   "",     long_barcode, "a b", "a\tb",
                              "a\rb", "a\nb", "a\vb",       "a\fb"};
    unsigned char mac[crypto_auth_hmacsha256_BYTES];
    for (size_t i = 0; i < sizeof gates / sizeof gates[0]; ++i) {
        TEST_ASSERT_EQUAL_INT(-1, gate_scan_mac(gates[i], 42, "GP-000000000001", key, mac));
        TEST_ASSERT_EQUAL_INT(-1,
                              gate_report_mac(gates[i], report_id, "GP-000000000001", key, mac));
    }
    for (size_t i = 0; i < sizeof barcodes / sizeof barcodes[0]; ++i) {
        TEST_ASSERT_EQUAL_INT(-1, gate_scan_mac("gate1", 42, barcodes[i], key, mac));
        TEST_ASSERT_EQUAL_INT(-1, gate_report_mac("gate1", report_id, barcodes[i], key, mac));
    }
    TEST_ASSERT_EQUAL_INT(-1, gate_scan_mac("gate1", 0, "GP-000000000001", key, mac));
    const char *ids[] = {NULL,
                         "",
                         "fedcba9876543210",
                         "fedcba98765432100123456789abcde",
                         "fedcba98765432100123456789abcdef0",
                         "FEDCBA98765432100123456789ABCDEF",
                         "gedcba98765432100123456789abcdef",
                         "fedcba98765432100123456789abcde|",
                         "fedcba98765432100123456789abcde "};
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; ++i)
        TEST_ASSERT_EQUAL_INT(-1, gate_report_mac("gate1", ids[i], "GP-000000000001", key, mac));
}

static void maximum_fields(void) {
    char gate[64], barcode[GATE_BARCODE_MAX + 1];
    memset(gate, 'g', sizeof gate - 1);
    gate[sizeof gate - 1] = 0;
    memset(barcode, 'b', sizeof barcode - 1);
    barcode[sizeof barcode - 1] = 0;
    unsigned char mac[crypto_auth_hmacsha256_BYTES];
    TEST_ASSERT_EQUAL_INT(0, gate_scan_mac(gate, UINT64_MAX, barcode, key, mac));
    TEST_ASSERT_EQUAL_INT(0, gate_report_mac(gate, report_id, barcode, key, mac));
    TEST_ASSERT_EQUAL_INT(
        0, gate_report_mac(gate, "00000000000000000000000000000000", barcode, key, mac));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(fixed_scan_message);
    RUN_TEST(fixed_report_message);
    RUN_TEST(invalid_fields);
    RUN_TEST(maximum_fields);
    return UNITY_END();
}
