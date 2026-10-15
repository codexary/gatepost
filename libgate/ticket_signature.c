#include "ticket_signature.h"
#include <stdio.h>
#include <string.h>

static int field_character(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
}

size_t gate_ticket_field_length(const char *field) {
    if (!field)
        return 0;
    size_t length = 0;
    while (field[length]) {
        unsigned char c = (unsigned char)field[length];
        if (length == GATE_TICKET_FIELD_MAX || !field_character(c))
            return 0;
        ++length;
    }
    return length;
}

int gate_ticket_sign(const char *key_id, const char *event_id, const char *ticket_id,
                     const char *seat, const unsigned char secret_key[crypto_sign_SECRETKEYBYTES],
                     char *out, size_t capacity, size_t *written) {
    if (!written)
        return -1;
    *written = 0;
    if (!secret_key)
        return -1;
    const char *fields[] = {key_id, event_id, ticket_id, seat};
    size_t lengths[4], message_length = 3;
    for (size_t i = 0; i < 4; ++i) {
        lengths[i] = gate_ticket_field_length(fields[i]);
        if (!lengths[i])
            return -1;
        message_length += 1 + lengths[i];
    }
    *written = message_length + 1 + crypto_sign_BYTES * 2;
    if (!out || capacity <= *written || sodium_init() < 0)
        return -1;

    /* Exactly one byte representation exists for each set of fields: no optional
       parts, no whitespace, and a fixed alphabet. This makes a signature over
       these message bytes meaningful. The final separator is not signed. */
    char barcode[GATE_SIGNED_BARCODE_MAX + 1];
    memcpy(barcode, "GP1", 3);
    size_t offset = 3;
    for (size_t i = 0; i < 4; ++i) {
        barcode[offset++] = '|';
        memcpy(barcode + offset, fields[i], lengths[i]);
        offset += lengths[i];
    }
    unsigned char signature[crypto_sign_BYTES];
    if (crypto_sign_detached(signature, NULL, (const unsigned char *)barcode, message_length,
                             secret_key) != 0)
        return -1;
    barcode[offset++] = '|';
    sodium_bin2hex(barcode + offset, sizeof barcode - offset, signature, sizeof signature);
    memcpy(out, barcode, *written + 1);
    return 0;
}

int gate_ticket_parse(const char *barcode, size_t length, gate_ticket_fields *fields) {
    if (!barcode || !fields || length < 140 || length > GATE_SIGNED_BARCODE_MAX ||
        memcmp(barcode, "GP1|", 4) != 0)
        return -1;

    gate_ticket_fields parsed = {0};
    char *out[] = {parsed.key_id, parsed.event_id, parsed.ticket_id, parsed.seat};
    size_t offset = 4;
    for (size_t i = 0; i < 4; ++i) {
        size_t count = 0;
        while (offset < length && barcode[offset] != '|') {
            if (count == GATE_TICKET_FIELD_MAX || !field_character((unsigned char)barcode[offset]))
                return -1;
            out[i][count++] = barcode[offset++];
        }
        if (!count || offset == length)
            return -1;
        ++offset;
    }
    if (length - offset != crypto_sign_BYTES * 2)
        return -1;
    for (size_t i = offset; i < length; ++i)
        if (!((barcode[i] >= '0' && barcode[i] <= '9') || (barcode[i] >= 'a' && barcode[i] <= 'f')))
            return -1;
    *fields = parsed;
    return 0;
}

void gate_ticket_log_field(char *out, size_t size, const char *barcode, size_t length) {
    gate_ticket_fields parsed;
    if (gate_ticket_parse(barcode, length, &parsed) == 0) {
        (void)snprintf(out, size, "ticket=%s", parsed.ticket_id);
        return;
    }
    int legacy = barcode && length == 15 && memcmp(barcode, "GP-", 3) == 0;
    for (size_t i = 3; legacy && i < length; ++i)
        legacy = barcode[i] >= '0' && barcode[i] <= '9';
    if (legacy)
        (void)snprintf(out, size, "ticket=%.*s", (int)length, barcode);
    else
        (void)snprintf(out, size, "length=%zu", length);
}

int gate_ticket_verify(const char *barcode, size_t length, const gate_ticket_key *keys,
                       size_t key_count, gate_ticket_fields *fields) {
    if (!keys || !fields || key_count < 1 || key_count > 2)
        return -1;
    for (size_t i = 0; i < key_count; ++i)
        if (!gate_ticket_field_length(keys[i].id))
            return -1;
    if (key_count == 2 && strcmp(keys[0].id, keys[1].id) == 0)
        return -1;
    gate_ticket_fields parsed;
    if (gate_ticket_parse(barcode, length, &parsed) != 0)
        return -1;
    size_t offset = length - crypto_sign_BYTES * 2;
    size_t message_length = offset - 1;
    const unsigned char *public_key = NULL;
    for (size_t i = 0; i < key_count; ++i)
        if (strcmp(parsed.key_id, keys[i].id) == 0)
            public_key = keys[i].public_key;
    if (!public_key || sodium_init() < 0)
        return -1;
    unsigned char signature[crypto_sign_BYTES];
    if (sodium_hex2bin(signature, sizeof signature, barcode + offset, length - offset, NULL, NULL,
                       NULL) != 0 ||
        crypto_sign_verify_detached(signature, (const unsigned char *)barcode, message_length,
                                    public_key) != 0)
        return -1;
    *fields = parsed;
    return 0;
}
