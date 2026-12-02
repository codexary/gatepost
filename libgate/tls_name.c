#include "tls_name.h"
#include <stddef.h>
#include <string.h>

const char *gate_tls_server_name(const char *configured) {
    if (!configured)
        return HUB_SERVICE_NAME_DEFAULT;
    size_t length = strlen(configured);
    if (length == 0 || length > 253)
        return NULL;
    size_t label_length = 0;
    for (size_t i = 0; i < length; ++i) {
        char c = configured[i];
        if (c == '.') {
            if (label_length == 0 || configured[i - 1] == '-')
                return NULL;
            label_length = 0;
            continue;
        }
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '-'))
            return NULL;
        if (c == '-' && label_length == 0)
            return NULL;
        if (++label_length > 63)
            return NULL;
    }
    return label_length && configured[length - 1] != '-' ? configured : NULL;
}
