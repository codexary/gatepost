#ifndef GATE_HUB_TLS_H
#define GATE_HUB_TLS_H
#include "protocol.h"
#include <netinet/in.h>
#include <openssl/ssl.h>

/* NULL means success; an unset configuration succeeds with a NULL context. */
const char *hub_tls_configure(SSL_CTX **context);
/* A successful handshake returns the validated URI SAN gate identity. */
/* callback runs around socket I/O, including the handshake. A positive timeout
   makes the gate-port socket non-blocking; zero preserves status listener I/O. */
SSL *hub_tls_accept(SSL_CTX *context, int fd, char gate_id[64], BIO_callback_fn_ex callback,
                    int timeout_ms, const char **failure_reason);
const char *hub_tls_failure_reason(SSL *tls, int invalid_identity);
void hub_tls_failure_note(int status_listener, const struct sockaddr_in *peer, const char *reason);
void hub_tls_success_note(int status_listener, const struct sockaddr_in *peer);
/* On TLS I/O failure, tls_error determines safe shutdown; deadlines use SYSCALL. */
int hub_tls_receive(SSL *tls, gate_frame_reader *reader, gate_message *message, int *tls_error,
                    int timeout_ms);
int hub_tls_send(SSL *tls, const gate_message *message, int *tls_error, int timeout_ms);
/* Longest wait for a rejected client to close after its failed handshake. */
enum { HUB_TLS_REJECT_LINGER_MS = 500 };
/* Call after a failed handshake, before close: sends FIN after the hub's alert and
   reads what the client still sends, so the close does not reset the connection. */
void hub_tls_linger_rejected(int fd, int linger_ms);
#endif
