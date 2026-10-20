#ifndef GATED_TLS_H
#define GATED_TLS_H
#include <openssl/ssl.h>

/* Gates check the hub certificate against this fixed service name, on 7000 and 8444. */
#define HUB_SERVICE_NAME "hub.venue.lan"

typedef struct {
    const char *ca;
    const char *cert;
    const char *key;
} gated_tls_files;

/* NULL means success; no TLS variables leaves the context NULL. */
const char *gated_tls_configure(SSL_CTX **context, const char *gate_id, gated_tls_files *files);
#endif
