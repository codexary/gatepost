#ifndef GATED_VERIFY_H
#define GATED_VERIFY_H
#include "ticket_signature.h"

typedef struct {
    gate_ticket_key keys[2];
    size_t count;
} gated_keys;

/* Read one or two distinct key-id:public-key-hex lines. A final LF is optional.
   Empty lines, invalid ids, duplicate ids and malformed keys fail the load.
   Leave keys unchanged on failure. */
int gated_keys_load(gated_keys *keys, const char *path);
#endif
