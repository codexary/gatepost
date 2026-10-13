#include "verify.h"
#include <stdio.h>
#include <string.h>

int gated_keys_load(gated_keys *keys, const char *path) {
    if (!keys || !path || sodium_init() < 0)
        return -1;
    FILE *file = fopen(path, "rb");
    if (!file)
        return -1;
    gated_keys loaded = {0};
    int failed = 0;
    for (;;) {
        char line[GATE_TICKET_FIELD_MAX + 1 + crypto_sign_PUBLICKEYBYTES * 2 + 1] = {0};
        size_t length = 0;
        int c;
        while ((c = fgetc(file)) != EOF && c != '\n') {
            if (c == '\0' || length == sizeof line - 1) {
                failed = 1;
                break;
            }
            line[length++] = (char)c;
        }
        if (failed || (c == EOF && length == 0))
            break;
        line[length] = '\0';
        char *colon = strchr(line, ':');
        if (loaded.count == 2 || !colon || colon == line || colon - line > GATE_TICKET_FIELD_MAX ||
            strlen(colon + 1) != crypto_sign_PUBLICKEYBYTES * 2) {
            failed = 1;
            break;
        }
        for (char *p = line; p < colon; ++p)
            if (!((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') ||
                  (*p >= '0' && *p <= '9') || *p == '-'))
                failed = 1;
        *colon = '\0';
        gate_ticket_key *key = &loaded.keys[loaded.count];
        if (failed || (loaded.count && strcmp(line, loaded.keys[0].id) == 0) ||
            sodium_hex2bin(key->public_key, sizeof key->public_key, colon + 1,
                           crypto_sign_PUBLICKEYBYTES * 2, NULL, NULL, NULL) != 0) {
            failed = 1;
            break;
        }
        memcpy(key->id, line, (size_t)(colon - line) + 1);
        ++loaded.count;
    }
    if (ferror(file))
        failed = 1;
    if (fclose(file) != 0)
        failed = 1;
    if (failed || loaded.count == 0)
        return -1;
    *keys = loaded;
    return 0;
}
