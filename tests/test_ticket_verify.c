#define _POSIX_C_SOURCE 200809L
#include "ticket_signature.h"
#include "unity.h"
#include "verify.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static gate_ticket_key keys[2];
static unsigned char secret[crypto_sign_SECRETKEYBYTES];

void setUp(void) {
    TEST_ASSERT(sodium_init() >= 0);
    strcpy(keys[0].id, "season1");
    strcpy(keys[1].id, "season2");
    TEST_ASSERT_EQUAL_INT(0, crypto_sign_keypair(keys[0].public_key, secret));
    unsigned char other_secret[crypto_sign_SECRETKEYBYTES];
    TEST_ASSERT_EQUAL_INT(0, crypto_sign_keypair(keys[1].public_key, other_secret));
    sodium_memzero(other_secret, sizeof other_secret);
}
void tearDown(void) { sodium_memzero(secret, sizeof secret); }

/* Sign raw bytes to ensure malformed messages fail even with a valid signature. */
static size_t raw_barcode(const char *message, char *barcode, size_t capacity) {
    size_t length = strlen(message);
    TEST_ASSERT(length + 130 <= capacity);
    unsigned char signature[crypto_sign_BYTES];
    TEST_ASSERT_EQUAL_INT(
        0, crypto_sign_detached(signature, NULL, (const unsigned char *)message, length, secret));
    memcpy(barcode, message, length + 1);
    barcode[length] = '|';
    sodium_bin2hex(barcode + length + 1, capacity - length - 1, signature, sizeof signature);
    return length + 129;
}

static void authenticated_fields(void) {
    char barcode[GATE_SIGNED_BARCODE_MAX + 1];
    size_t length = raw_barcode("GP1|season1|event7|ticket42|A1", barcode, sizeof barcode);
    gate_ticket_fields fields;
    TEST_ASSERT_EQUAL_INT(0, gate_ticket_verify(barcode, length, keys, 2, &fields));
    TEST_ASSERT_EQUAL_STRING("season1", fields.key_id);
    TEST_ASSERT_EQUAL_STRING("event7", fields.event_id);
    TEST_ASSERT_EQUAL_STRING("ticket42", fields.ticket_id);
    TEST_ASSERT_EQUAL_STRING("A1", fields.seat);
    gate_ticket_key swapped[] = {keys[1], keys[0]};
    TEST_ASSERT_EQUAL_INT(0, gate_ticket_verify(barcode, length, swapped, 2, &fields));
}

static void maximum_fields(void) {
    char field[64], barcode[GATE_SIGNED_BARCODE_MAX + 1];
    memset(field, 'Z', 63);
    field[63] = '\0';
    strcpy(keys[0].id, field);
    size_t length;
    TEST_ASSERT_EQUAL_INT(
        0, gate_ticket_sign(field, field, field, field, secret, barcode, sizeof barcode, &length));
    gate_ticket_fields fields;
    TEST_ASSERT_EQUAL_INT(0, gate_ticket_verify(barcode, length, keys, 1, &fields));
    TEST_ASSERT_EQUAL_STRING(field, fields.key_id);
    TEST_ASSERT_EQUAL_STRING(field, fields.event_id);
    TEST_ASSERT_EQUAL_STRING(field, fields.ticket_id);
    TEST_ASSERT_EQUAL_STRING(field, fields.seat);
    TEST_ASSERT_EQUAL_INT(0, gate_ticket_parse(barcode, length, &fields));
    TEST_ASSERT_EQUAL_STRING(field, fields.ticket_id);
}

static void malformed_signed_fields(void) {
    char too_long[65];
    memset(too_long, 'a', 64);
    too_long[64] = '\0';
    const char *invalid[] = {"", too_long, "a|b", "a b", "a_b", "\x80", "a\n"};
    for (size_t i = 0; i < 4; ++i)
        for (size_t j = 0; j < sizeof invalid / sizeof invalid[0]; ++j) {
            const char *values[] = {"season1", "event7", "ticket42", "A1"};
            values[i] = invalid[j];
            char message[300], barcode[450];
            (void)snprintf(message, sizeof message, "GP1|%s|%s|%s|%s", values[0], values[1],
                           values[2], values[3]);
            size_t length = raw_barcode(message, barcode, sizeof barcode);
            gate_ticket_fields fields;
            memset(&fields, 'X', sizeof fields);
            gate_ticket_fields before = fields;
            TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, length, keys, 1, &fields));
            TEST_ASSERT_EQUAL_MEMORY(&before, &fields, sizeof fields);
            TEST_ASSERT_EQUAL_INT(-1, gate_ticket_parse(barcode, length, &fields));
            TEST_ASSERT_EQUAL_MEMORY(&before, &fields, sizeof fields);
        }
    const char *messages[] = {"GP2|season1|event7|ticket42|A1", "GP1|season1|event7|ticket42",
                              "GP1|season1|event7|ticket42|A1|extra"};
    for (size_t i = 0; i < sizeof messages / sizeof messages[0]; ++i) {
        char barcode[450];
        size_t length = raw_barcode(messages[i], barcode, sizeof barcode);
        gate_ticket_fields fields;
        TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, length, keys, 1, &fields));
    }
}

static void signature_encoding_and_tampering(void) {
    char barcode[450], changed[450];
    size_t length = raw_barcode("GP1|season1|event7|ticket42|A1", barcode, sizeof barcode);
    gate_ticket_fields fields;
    for (size_t n = 0; n < length; ++n)
        TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, n, keys, 1, &fields));
    memcpy(changed, barcode, length);
    changed[length] = '\n';
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(changed, length + 1, keys, 1, &fields));
    changed[length] = '\0';
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(changed, length + 1, keys, 1, &fields));
    for (size_t i = length - 128; i < length; ++i)
        if (changed[i] >= 'a' && changed[i] <= 'f')
            changed[i] -= 'a' - 'A';
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(changed, length, keys, 1, &fields));
    memcpy(changed, barcode, length);
    changed[length - 1] = changed[length - 1] == '0' ? '1' : '0';
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(changed, length, keys, 1, &fields));
    memcpy(changed, barcode, length);
    changed[4] = '\0';
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(changed, length, keys, 1, &fields));
    barcode[17] = '8';
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, length, keys, 1, &fields));
}

/* Parsing exposes bounded but unauthenticated fields; it never grants admission. */
static void format_only_fields(void) {
    char barcode[450];
    size_t length = raw_barcode("GP1|unknown|event7|ticket42|A1", barcode, sizeof barcode);
    barcode[length - 1] = barcode[length - 1] == '0' ? '1' : '0';
    gate_ticket_fields fields;
    TEST_ASSERT_EQUAL_INT(0, gate_ticket_parse(barcode, length, &fields));
    TEST_ASSERT_EQUAL_STRING("unknown", fields.key_id);
    TEST_ASSERT_EQUAL_STRING("event7", fields.event_id);
    TEST_ASSERT_EQUAL_STRING("ticket42", fields.ticket_id);
    TEST_ASSERT_EQUAL_STRING("A1", fields.seat);
    gate_ticket_fields before = fields;
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, length, keys, 1, &fields));
    TEST_ASSERT_EQUAL_MEMORY(&before, &fields, sizeof fields);
    for (size_t n = 0; n < length; ++n) {
        TEST_ASSERT_EQUAL_INT(-1, gate_ticket_parse(barcode, n, &fields));
        TEST_ASSERT_EQUAL_MEMORY(&before, &fields, sizeof fields);
    }
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_parse(NULL, length, &fields));
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_parse(barcode, length, NULL));
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_parse(barcode, length + 1, &fields));
    TEST_ASSERT_EQUAL_MEMORY(&before, &fields, sizeof fields);
    barcode[length - 1] = 'A';
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_parse(barcode, length, &fields));
    TEST_ASSERT_EQUAL_MEMORY(&before, &fields, sizeof fields);
}

static void log_fields(void) {
    char barcode[450], field[80];
    size_t length = raw_barcode("GP1|season1|event7|ticket42|A1", barcode, sizeof barcode);
    gate_ticket_log_field(field, sizeof field, barcode, length);
    TEST_ASSERT_EQUAL_STRING("ticket=ticket42", field);
    /* A canonical but forged barcode still names its unauthenticated id. */
    barcode[length - 1] = barcode[length - 1] == '0' ? '1' : '0';
    gate_ticket_log_field(field, sizeof field, barcode, length);
    TEST_ASSERT_EQUAL_STRING("ticket=ticket42", field);
    /* Uppercase hex is non-canonical even with otherwise valid signed fields. */
    barcode[length - 1] = 'A';
    gate_ticket_log_field(field, sizeof field, barcode, length);
    TEST_ASSERT_EQUAL_STRING("length=159", field);

    const struct {
        const char *barcode;
        const char *field;
    } cases[] = {{"GP-000000000000", "ticket=GP-000000000000"},
                 {"GP-00000000000x", "length=15"},
                 {"GP-00000000000", "length=14"},
                 {"GP-0000000000000", "length=16"},
                 {"GP1|season1|event7", "length=18"},
                 {"", "length=0"}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        gate_ticket_log_field(field, sizeof field, cases[i].barcode, strlen(cases[i].barcode));
        TEST_ASSERT_EQUAL_STRING(cases[i].field, field);
    }
    char legacy[15];
    memcpy(legacy, "GP-123456789012", sizeof legacy);
    gate_ticket_log_field(field, sizeof field, legacy, sizeof legacy);
    TEST_ASSERT_EQUAL_STRING("ticket=GP-123456789012", field);
    char long_input[511];
    memset(long_input, 'X', sizeof long_input);
    gate_ticket_log_field(field, sizeof field, long_input, sizeof long_input);
    TEST_ASSERT_EQUAL_STRING("length=511", field);
}

static void key_selection(void) {
    char barcode[450];
    size_t length = raw_barcode("GP1|season1|event7|ticket42|A1", barcode, sizeof barcode);
    gate_ticket_fields fields;
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, length, keys + 1, 1, &fields));
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, length, keys, 0, &fields));
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, length, keys, 3, &fields));
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(NULL, length, keys, 1, &fields));
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, length, NULL, 1, &fields));
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, length, keys, 1, NULL));
    memcpy(keys[0].public_key, keys[1].public_key, sizeof keys[0].public_key);
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, length, keys, 1, &fields));
    strcpy(keys[1].id, keys[0].id);
    TEST_ASSERT_EQUAL_INT(-1, gate_ticket_verify(barcode, length, keys, 2, &fields));
}

static int load_bytes(const char *contents, size_t size, gated_keys *loaded) {
    char path[] = "/tmp/gate-keys-XXXXXX";
    int fd = mkstemp(path);
    TEST_ASSERT(fd >= 0);
    int written = (int)write(fd, contents, size);
    int closed = close(fd);
    int result = gated_keys_load(loaded, path);
    int removed = unlink(path);
    TEST_ASSERT_EQUAL_INT((int)size, written);
    TEST_ASSERT_EQUAL_INT(0, closed);
    TEST_ASSERT_EQUAL_INT(0, removed);
    return result;
}

static void keyring_format(void) {
    char hex[65], first[140], both[280];
    sodium_bin2hex(hex, sizeof hex, keys[0].public_key, sizeof keys[0].public_key);
    (void)snprintf(first, sizeof first, "season1:%s\n", hex);
    sodium_bin2hex(hex, sizeof hex, keys[1].public_key, sizeof keys[1].public_key);
    (void)snprintf(both, sizeof both, "%sseason2:%s\n", first, hex);
    gated_keys loaded;
    TEST_ASSERT_EQUAL_INT(0, load_bytes(first, strlen(first), &loaded));
    TEST_ASSERT_EQUAL_UINT(1, loaded.count);
    TEST_ASSERT_EQUAL_MEMORY(keys[0].public_key, loaded.keys[0].public_key, 32);
    TEST_ASSERT_EQUAL_INT(0, load_bytes(both, strlen(both), &loaded));
    TEST_ASSERT_EQUAL_UINT(2, loaded.count);
    TEST_ASSERT_EQUAL_MEMORY(keys[1].public_key, loaded.keys[1].public_key, 32);
    TEST_ASSERT_EQUAL_INT(0, load_bytes(both, strlen(both) - 1, &loaded));
    char long_id[64];
    memset(long_id, 'a', 63);
    long_id[63] = '\0';
    (void)snprintf(first, sizeof first, "%s:%s", long_id, hex);
    TEST_ASSERT_EQUAL_INT(0, load_bytes(first, strlen(first), &loaded));
    TEST_ASSERT_EQUAL_STRING(long_id, loaded.keys[0].id);

    const char *invalid[] = {"",
                             "\n",
                             "season1",
                             ":%s\n",
                             "bad_id:%s\n",
                             "bad id:%s\n",
                             "season1:%s\r\n",
                             "season1:%s0\n",
                             "season1:%s\n\n",
                             "season1:%s\nseason1:%s\n",
                             "season1:%s\nseason2:%s\nseason3:%s\n"};
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        char contents[450];
        (void)snprintf(contents, sizeof contents, invalid[i], hex, hex, hex);
        TEST_ASSERT_EQUAL_INT(-1, load_bytes(contents, strlen(contents), &loaded));
    }
    (void)snprintf(first, sizeof first, "%sa:%s", long_id, hex);
    TEST_ASSERT_EQUAL_INT(-1, load_bytes(first, strlen(first), &loaded));
    (void)snprintf(first, sizeof first, "season1:%s\n", hex);
    first[10] = 'g';
    TEST_ASSERT_EQUAL_INT(-1, load_bytes(first, strlen(first), &loaded));
    first[10] = '\0';
    TEST_ASSERT_EQUAL_INT(-1, load_bytes(first, 73, &loaded));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(authenticated_fields);
    RUN_TEST(maximum_fields);
    RUN_TEST(malformed_signed_fields);
    RUN_TEST(signature_encoding_and_tampering);
    RUN_TEST(format_only_fields);
    RUN_TEST(log_fields);
    RUN_TEST(key_selection);
    RUN_TEST(keyring_format);
    return UNITY_END();
}
