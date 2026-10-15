#ifndef GATE_TICKET_SIGNATURE_H
#define GATE_TICKET_SIGNATURE_H
#include <sodium.h>
#include <stddef.h>

enum { GATE_TICKET_FIELD_MAX = 63, GATE_SIGNED_BARCODE_MAX = 388 };

/* Return the length of a NUL-terminated field of 1-63 ASCII letters, digits or
   hyphens, or zero for NULL, empty or invalid fields. */
size_t gate_ticket_field_length(const char *field);

/* Return 0 on success, -1 on invalid input, insufficient capacity or signing failure.
   Fields are NUL-terminated strings of 1-63 ASCII letters, digits or hyphens.
   On valid fields, *written is the required barcode length, excluding the NUL;
   capacity must be at least *written + 1. On invalid input, *written is zero.
   written and secret_key are required. A NULL out can query the required length
   (returns -1). The output buffer is unchanged on failure. */
int gate_ticket_sign(const char *key_id, const char *event_id, const char *ticket_id,
                     const char *seat, const unsigned char secret_key[crypto_sign_SECRETKEYBYTES],
                     char *out, size_t capacity, size_t *written);

typedef struct {
    char id[GATE_TICKET_FIELD_MAX + 1];
    unsigned char public_key[crypto_sign_PUBLICKEYBYTES];
} gate_ticket_key;

typedef struct {
    char key_id[GATE_TICKET_FIELD_MAX + 1];
    char event_id[GATE_TICKET_FIELD_MAX + 1];
    char ticket_id[GATE_TICKET_FIELD_MAX + 1];
    char seat[GATE_TICKET_FIELD_MAX + 1];
} gate_ticket_fields;

/* Parse exactly length bytes, excluding any NUL terminator. Check only the
   canonical format, including lowercase signature hex. Return 0 and copy the
   UNAUTHENTICATED fields on success; return -1 and leave fields unchanged on
   failure. Parsed fields are suitable for diagnostics, never for admission:
   the caller must still use gate_ticket_verify to authenticate the ticket. */
int gate_ticket_parse(const char *barcode, size_t length, gate_ticket_fields *fields);

/* Format exactly length barcode bytes for logs, without requiring a NUL:
   ticket=<id> for canonical signed format, ticket=<code> for GP- plus exactly
   12 digits, otherwise length=<bytes>. Format only: ids are UNAUTHENTICATED,
   never admission evidence. Write a NUL-terminated field when size > 0;
   smaller buffers truncate as snprintf does. Use at least 80 bytes for a full
   field. The caller must still authenticate tickets before admission. */
void gate_ticket_log_field(char *out, size_t size, const char *barcode, size_t length);

/* Verify exactly length bytes, excluding any NUL terminator. Only the canonical
   format and lowercase signature hex are accepted. keys contains 1 or 2 keys
   with distinct, NUL-terminated ids. Return 0 and copy the authenticated fields
   on success; return -1 and leave fields unchanged on failure. */
int gate_ticket_verify(const char *barcode, size_t length, const gate_ticket_key *keys,
                       size_t key_count, gate_ticket_fields *fields);
#endif
