#ifndef GATE_TICKET_SIGNATURE_H
#define GATE_TICKET_SIGNATURE_H
#include <sodium.h>
#include <stddef.h>

enum { GATE_TICKET_FIELD_MAX = 63, GATE_SIGNED_BARCODE_MAX = 388 };

/* Return 0 on success, -1 on invalid input, insufficient capacity or signing failure.
   Fields are NUL-terminated strings of 1-63 ASCII letters, digits or hyphens.
   On valid fields, *written is the required barcode length, excluding the NUL;
   capacity must be at least *written + 1. On invalid input, *written is zero.
   written and secret_key are required. A NULL out can query the required length
   (returns -1). The output buffer is unchanged on failure. */
int gate_ticket_sign(const char *key_id, const char *event_id, const char *ticket_id,
                     const char *seat, const unsigned char secret_key[crypto_sign_SECRETKEYBYTES],
                     char *out, size_t capacity, size_t *written);
#endif
