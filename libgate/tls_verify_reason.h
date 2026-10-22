#ifndef GATE_TLS_VERIFY_REASON_H
#define GATE_TLS_VERIFY_REASON_H
#include <openssl/ssl.h>
/* NULL means that certificate verification succeeded. */
const char *gate_tls_verify_reason(long verify_result);
int gate_tls_received_alert(void);
void gate_tls_log_own_certificate(SSL_CTX *context);
#endif
