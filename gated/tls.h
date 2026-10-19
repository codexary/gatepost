#ifndef GATED_TLS_H
#define GATED_TLS_H
#include <openssl/ssl.h>

/* NULL means success; no TLS variables leaves the context NULL. */
const char *gated_tls_configure(SSL_CTX **context, const char *gate_id);
#endif
