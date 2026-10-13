#include "ticket_signature.h"
#include "unity.h"
#include <stdio.h>
#include <string.h>

static unsigned char public_key[crypto_sign_PUBLICKEYBYTES];
static unsigned char secret_key[crypto_sign_SECRETKEYBYTES];

void setUp(void) {
    TEST_ASSERT(sodium_init() >= 0);
    TEST_ASSERT_EQUAL_INT(0, crypto_sign_keypair(public_key, secret_key));
}
void tearDown(void) { sodium_memzero(secret_key, sizeof secret_key); }

static void verify_barcode(const char *barcode, const char *message) {
    size_t length = strlen(message);
    TEST_ASSERT_EQUAL_UINT(length + 1 + 128, strlen(barcode));
    TEST_ASSERT_EQUAL_MEMORY(message, barcode, length);
    TEST_ASSERT_EQUAL_CHAR('|', barcode[length]);
    unsigned char signature[crypto_sign_BYTES];
    TEST_ASSERT_EQUAL_INT(0, sodium_hex2bin(signature, sizeof signature, barcode + length + 1, 128,
                                            NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(0, crypto_sign_verify_detached(signature, (const unsigned char *)barcode,
                                                         length, public_key));
    char changed[GATE_SIGNED_BARCODE_MAX + 1];
    memcpy(changed, barcode, length);
    changed[length - 1] = changed[length - 1] == '1' ? '2' : '1';
    TEST_ASSERT_EQUAL_INT(-1, crypto_sign_verify_detached(signature, (const unsigned char *)changed,
                                                          length, public_key));
}

static void known_message(void) {
    char barcode[GATE_SIGNED_BARCODE_MAX + 1];
    size_t written = 0;
    TEST_ASSERT_EQUAL_INT(0, gate_ticket_sign("Key-1", "Event-2026", "Ticket-42", "A-7", secret_key,
                                              barcode, sizeof barcode, &written));
    TEST_ASSERT_EQUAL_UINT(strlen(barcode), written);
    verify_barcode(barcode, "GP1|Key-1|Event-2026|Ticket-42|A-7");
}

static void invalid_fields(void) {
    char too_long[65];
    memset(too_long, 'a', 64);
    too_long[64] = '\0';
    const char *invalid[] = {"", too_long, "a|b", "a b", "\x80", NULL};
    for (size_t field = 0; field < 4; ++field) {
        for (size_t value = 0; value < sizeof invalid / sizeof invalid[0]; ++value) {
            const char *fields[] = {"k", "e", "t", "s"};
            fields[field] = invalid[value];
            char barcode[GATE_SIGNED_BARCODE_MAX + 1] = "unchanged";
            size_t written = 123;
            TEST_ASSERT_EQUAL_INT(-1,
                                  gate_ticket_sign(fields[0], fields[1], fields[2], fields[3],
                                                   secret_key, barcode, sizeof barcode, &written));
            TEST_ASSERT_EQUAL_UINT(0, written);
            TEST_ASSERT_EQUAL_STRING("unchanged", barcode);
        }
    }
}

static void maximum_length(void) {
    char field[64], message[260], barcode[GATE_SIGNED_BARCODE_MAX + 1];
    memset(field, 'Z', 63);
    field[63] = '\0';
    TEST_ASSERT_EQUAL_INT(
        259, snprintf(message, sizeof message, "GP1|%s|%s|%s|%s", field, field, field, field));
    size_t written = 0;
    TEST_ASSERT_EQUAL_INT(0, gate_ticket_sign(field, field, field, field, secret_key, barcode,
                                              sizeof barcode, &written));
    TEST_ASSERT_EQUAL_UINT(388, written);
    TEST_ASSERT_EQUAL_CHAR('\0', barcode[388]);
    verify_barcode(barcode, message);
}

static void buffer_capacity(void) {
    char barcode[GATE_SIGNED_BARCODE_MAX + 1];
    size_t written = 0;
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_sign("k", "e", "t", "s", secret_key, NULL, 0, &written));
    TEST_ASSERT_EQUAL_UINT(140, written);
    for (size_t capacity = 0; capacity <= written; ++capacity) {
        memset(barcode, 'X', sizeof barcode);
        TEST_ASSERT_EQUAL_INT(
            -1, gate_ticket_sign("k", "e", "t", "s", secret_key, barcode, capacity, &written));
        TEST_ASSERT_EQUAL_UINT(140, written);
        for (size_t i = 0; i < sizeof barcode; ++i)
            TEST_ASSERT_EQUAL_CHAR('X', barcode[i]);
    }
    TEST_ASSERT_EQUAL_INT(
        0, gate_ticket_sign("k", "e", "t", "s", secret_key, barcode, written + 1, &written));
    TEST_ASSERT_EQUAL_CHAR('\0', barcode[written]);
    TEST_ASSERT_EQUAL_CHAR('X', barcode[written + 1]);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(known_message);
    RUN_TEST(invalid_fields);
    RUN_TEST(maximum_length);
    RUN_TEST(buffer_capacity);
    return UNITY_END();
}
