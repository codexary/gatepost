#ifndef GATE_HUB_TLS_H
#define GATE_HUB_TLS_H
#include "protocol.h"
#include <openssl/ssl.h>

/* NULL means success; an unset configuration succeeds with a NULL context. */
const char *hub_tls_configure(SSL_CTX **context);
/* A successful handshake returns the validated URI SAN gate identity. */
SSL *hub_tls_accept(SSL_CTX *context, int fd, char gate_id[64]);
/* On TLS I/O failure, tls_error receives SSL_get_error for safe shutdown. */
int hub_tls_receive(SSL *tls, gate_frame_reader *reader, gate_message *message, int *tls_error);
int hub_tls_send(SSL *tls, const gate_message *message, int *tls_error);
#endif
