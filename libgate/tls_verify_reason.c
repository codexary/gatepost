#define _POSIX_C_SOURCE 200809L
#include "tls_verify_reason.h"
#include "log.h"
#include <openssl/err.h>
#include <openssl/x509_vfy.h>
#include <stdatomic.h>

const char *gate_tls_verify_reason(long result) {
    switch (result) {
    case X509_V_OK:
        return NULL;
    case X509_V_ERR_CERT_HAS_EXPIRED:
        return "certificate_expired";
    case X509_V_ERR_CERT_NOT_YET_VALID:
        return "certificate_not_yet_valid";
    case X509_V_ERR_HOSTNAME_MISMATCH:
        return "certificate_name_mismatch";
    case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT:
    case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY:
    case X509_V_ERR_SELF_SIGNED_CERT_IN_CHAIN:
    case X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT:
    case X509_V_ERR_UNABLE_TO_VERIFY_LEAF_SIGNATURE:
    case X509_V_ERR_CERT_UNTRUSTED:
        return "certificate_untrusted";
    default:
        return "certificate_invalid";
    }
}

int gate_tls_received_alert(void) {
    unsigned long error = ERR_peek_last_error();
    int code = ERR_GET_REASON(error);
    /* OpenSSL encodes received fatal TLS alerts as 1000 + alert number. */
    return ERR_GET_LIB(error) == ERR_LIB_SSL && code >= 1000 && code < 1256;
}

void gate_tls_log_own_certificate(SSL_CTX *context) {
    static atomic_flag logged = ATOMIC_FLAG_INIT;
    X509 *certificate = SSL_CTX_get0_certificate(context);
    if (!certificate)
        return;
    const char *state = NULL;
    if (X509_cmp_current_time(X509_get0_notAfter(certificate)) < 0)
        state = "expired";
    else if (X509_cmp_current_time(X509_get0_notBefore(certificate)) > 0)
        state = "not_yet_valid";
    if (state && !atomic_flag_test_and_set(&logged))
        gate_log("ERROR", "tls_certificate", "state=%s", state);
}
