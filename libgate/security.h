#ifndef GATE_SECURITY_H
#define GATE_SECURITY_H
#include <sodium.h>
#include <stdint.h>

/* Authenticate GS1|<gate-id>|<decimal sequence>|<barcode>, without a trailing NUL.
   The scan sequence must be nonzero.
   Gate ids are 1-63 ASCII letters, digits or hyphens; barcodes are nonempty,
   at most GATE_BARCODE_MAX bytes and contain no whitespace. Return 0 or -1. */
int gate_scan_mac(const char *gate_id, uint64_t sequence, const char *barcode,
                  const unsigned char key[crypto_auth_hmacsha256_KEYBYTES],
                  unsigned char mac[crypto_auth_hmacsha256_BYTES]);

/* Authenticate GR1|<gate-id>|<report-id>|<barcode>, without a trailing NUL.
   The report id is exactly 32 lowercase hex characters; other field rules and
   return values are the same as gate_scan_mac. */
int gate_report_mac(const char *gate_id, const char *report_id, const char *barcode,
                    const unsigned char key[crypto_auth_hmacsha256_KEYBYTES],
                    unsigned char mac[crypto_auth_hmacsha256_BYTES]);

/* Read exactly 64 hex characters and LF from directory/role/gate-id.hex.
   Return 0 on success; on failure return -1 and clear the output key. */
int gate_mac_key_load(const char *directory, const char *role, const char *gate_id,
                      unsigned char key[crypto_auth_hmacsha256_KEYBYTES]);
#endif
