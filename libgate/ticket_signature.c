#include "ticket_signature.h"
#include <string.h>

static size_t field_length(const char *field) {
    if (!field)
        return 0;
    size_t length = 0;
    while (field[length]) {
        unsigned char c = (unsigned char)field[length];
        if (length == GATE_TICKET_FIELD_MAX || !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                                                 (c >= '0' && c <= '9') || c == '-'))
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
        lengths[i] = field_length(fields[i]);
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
