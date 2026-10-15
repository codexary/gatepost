#include "security.h"
#include "tickets.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static int field_ok(const char *text) {
    if (!text || !*text || strlen(text) > 63)
        return 0;
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p)
        if (!((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') ||
              *p == '-'))
            return 0;
    return 1;
}

static int message_mac(const char *prefix, const char *gate_id, const char *identity,
                       const char *barcode,
                       const unsigned char key[crypto_auth_hmacsha256_KEYBYTES],
                       unsigned char mac[crypto_auth_hmacsha256_BYTES]) {
    if (!key || !mac || !field_ok(gate_id) || !barcode || !*barcode ||
        strlen(barcode) > GATE_BARCODE_MAX || strpbrk(barcode, " \t\r\n\v\f") || sodium_init() < 0)
        return -1;
    char payload[GATE_BARCODE_MAX + 103];
    int length =
        snprintf(payload, sizeof payload, "%s|%s|%s|%s", prefix, gate_id, identity, barcode);
    if (length < 0 || (size_t)length >= sizeof payload)
        return -1;
    return crypto_auth_hmacsha256(mac, (const unsigned char *)payload, (size_t)length, key);
}

int gate_scan_mac(const char *gate_id, uint64_t sequence, const char *barcode,
                  const unsigned char key[crypto_auth_hmacsha256_KEYBYTES],
                  unsigned char mac[crypto_auth_hmacsha256_BYTES]) {
    if (!sequence)
        return -1;
    char decimal[21];
    snprintf(decimal, sizeof decimal, "%" PRIu64, sequence);
    return message_mac("GS1", gate_id, decimal, barcode, key, mac);
}

int gate_report_mac(const char *gate_id, const char *report_id, const char *barcode,
                    const unsigned char key[crypto_auth_hmacsha256_KEYBYTES],
                    unsigned char mac[crypto_auth_hmacsha256_BYTES]) {
    if (!report_id || strlen(report_id) != 32)
        return -1;
    for (size_t i = 0; i < 32; ++i)
        if (!((report_id[i] >= '0' && report_id[i] <= '9') ||
              (report_id[i] >= 'a' && report_id[i] <= 'f')))
            return -1;
    return message_mac("GR1", gate_id, report_id, barcode, key, mac);
}

int gate_mac_key_load(const char *directory, const char *role, const char *gate_id,
                      unsigned char key[crypto_auth_hmacsha256_KEYBYTES]) {
    if (!key)
        return -1;
    sodium_memzero(key, crypto_auth_hmacsha256_KEYBYTES);
    if (!directory || !*directory || !field_ok(role) || !field_ok(gate_id) || sodium_init() < 0)
        return -1;
    char path[512];
    int length = snprintf(path, sizeof path, "%s/%s/%s.hex", directory, role, gate_id);
    if (length < 0 || (size_t)length >= sizeof path)
        return -1;
    FILE *file = fopen(path, "rb");
    if (!file)
        return -1;
    if (setvbuf(file, NULL, _IONBF, 0) != 0) {
        fclose(file);
        return -1;
    }
    char hex[66] = {0};
    size_t count = fread(hex, 1, sizeof hex, file);
    int valid = count == 65 && hex[64] == '\n' && !ferror(file);
    if (fclose(file) != 0)
        valid = 0;
    if (valid)
        valid =
            sodium_hex2bin(key, crypto_auth_hmacsha256_KEYBYTES, hex, 64, NULL, NULL, NULL) == 0;
    sodium_memzero(hex, sizeof hex);
    if (!valid)
        sodium_memzero(key, crypto_auth_hmacsha256_KEYBYTES);
    return valid ? 0 : -1;
}
