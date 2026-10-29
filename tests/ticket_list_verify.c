#include "verify.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "usage: ticket_list_verify <keyring> <event> <list>\n");
        return 1;
    }
    gated_keys keys = {0};
    if (gated_keys_load(&keys, argv[1]) != 0) {
        puts("line=0 reason=invalid_keyring");
        return 1;
    }
    FILE *list = fopen(argv[3], "rb");
    if (!list) {
        puts("line=0 reason=cannot_open_list");
        return 1;
    }
    char line[GATE_SIGNED_BARCODE_MAX + 1];
    size_t number = 0;
    const char *reason = NULL;
    for (;;) {
        size_t length = 0;
        int c;
        while ((c = fgetc(list)) != EOF && c != '\n') {
            if (c == '\0') {
                reason = "malformed";
                break;
            }
            if (length == sizeof line - 1) {
                reason = "line_too_long";
                break;
            }
            line[length++] = (char)c;
        }
        if (reason) {
            ++number;
            break;
        }
        if (c == EOF && length == 0)
            break;
        ++number;
        line[length] = '\0';
        gate_ticket_fields fields;
        if (gate_ticket_parse(line, length, &fields) != 0)
            reason = "malformed";
        else if (gate_ticket_verify(line, length, keys.keys, keys.count, &fields) != 0)
            reason = "signature_invalid";
        else if (strcmp(fields.event_id, argv[2]) != 0)
            reason = "event_mismatch";
        if (reason)
            break;
    }
    if (!reason && ferror(list)) {
        ++number;
        reason = "read_error";
    }
    if (fclose(list) != 0 && !reason) {
        ++number;
        reason = "read_error";
    }
    if (reason) {
        printf("line=%zu reason=%s\n", number, reason);
        return 1;
    }
    printf("verified=%zu\n", number);
    return 0;
}
