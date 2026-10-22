#include "tls.h"
#include "ticket_signature.h"
#include "tls_verify_reason.h"
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/x509v3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Keep the URI rules aligned with gate-hub/tls.c. */
static int certificate_gate_id(X509 *cert, char gate_id[64]) {
    GENERAL_NAMES *names = X509_get_ext_d2i(cert, NID_subject_alt_name, NULL, NULL);
    if (!names)
        return -1;
    static const char prefix[] = "urn:elsworne:gatepost:gate:";
    const size_t prefix_length = sizeof prefix - 1;
    int found = 0;
    for (int i = 0; i < sk_GENERAL_NAME_num(names); ++i) {
        const GENERAL_NAME *name = sk_GENERAL_NAME_value(names, i);
        if (name->type != GEN_URI)
            continue;
        const ASN1_IA5STRING *uri = name->d.uniformResourceIdentifier;
        int length = ASN1_STRING_length(uri);
        const unsigned char *bytes = ASN1_STRING_get0_data(uri);
        if (length < (int)prefix_length || memcmp(bytes, prefix, prefix_length) != 0)
            continue;
        size_t size = (size_t)length - prefix_length;
        /* Ambiguous identities and embedded NULs must not become a gate name. */
        if (found || !size || size >= 64 || memchr(bytes + prefix_length, 0, size)) {
            found = 0;
            break;
        }
        memcpy(gate_id, bytes + prefix_length, size);
        gate_id[size] = 0;
        if (gate_ticket_field_length(gate_id) != size) {
            found = 0;
            break;
        }
        found = 1;
    }
    GENERAL_NAMES_free(names);
    return found ? 0 : -1;
}

static int readable(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file)
        return 0;
    unsigned char buffer[4096];
    while (fread(buffer, 1, sizeof buffer, file) != 0) {
    }
    int okay = !ferror(file);
    if (fclose(file) != 0)
        okay = 0;
    return okay;
}

/* Startup is non-interactive, including when an encrypted key is supplied. */
static int no_password(char *buffer, int size, int writing, void *argument) {
    (void)buffer;
    (void)size;
    (void)writing;
    (void)argument;
    return 0;
}

const char *gated_tls_configure(SSL_CTX **context, const char *gate_id, gated_tls_files *files) {
    const char *ca = getenv("GATEPOST_TLS_CA");
    const char *cert = getenv("GATEPOST_TLS_CERT");
    const char *key = getenv("GATEPOST_TLS_KEY");
    *context = NULL;
    *files = (gated_tls_files){0};
    if (!ca && !cert && !key) {
#ifdef GATEPOST_TEST_BUILD
        return NULL;
#else
        return "tls_required";
#endif
    }
    if (!ca || !cert || !key)
        return "tls_incomplete";
    if (!readable(ca) || !readable(cert) || !readable(key))
        return "tls_unreadable";

    const char *reason = "tls_invalid";
    SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
    EVP_PKEY *private_key = NULL;
    BIO *key_file = NULL;
    if (!ctx)
        goto finish;
    if (SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION) != 1 ||
        SSL_CTX_set_max_proto_version(ctx, TLS1_3_VERSION) != 1 ||
        SSL_CTX_load_verify_locations(ctx, ca, NULL) != 1 ||
        SSL_CTX_use_certificate_chain_file(ctx, cert) != 1 ||
        SSL_CTX_set_purpose(ctx, X509_PURPOSE_SSL_SERVER) != 1)
        goto finish;
    key_file = BIO_new_file(key, "rb");
    if (!key_file) {
        reason = "tls_unreadable";
        goto finish;
    }
    private_key = PEM_read_bio_PrivateKey(key_file, NULL, no_password, NULL);
    if (!private_key)
        goto finish;
    if (X509_check_private_key(SSL_CTX_get0_certificate(ctx), private_key) != 1) {
        reason = "tls_key_mismatch";
        goto finish;
    }
    if (SSL_CTX_use_PrivateKey(ctx, private_key) != 1)
        goto finish;
    char certificate_id[64];
    if (certificate_gate_id(SSL_CTX_get0_certificate(ctx), certificate_id) != 0 ||
        strcmp(certificate_id, gate_id) != 0) {
        reason = "tls_gate_mismatch";
        goto finish;
    }
    gate_tls_log_own_certificate(ctx);
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, NULL);
    SSL_CTX_set_session_cache_mode(ctx, SSL_SESS_CACHE_OFF);
    *context = ctx;
    *files = (gated_tls_files){.ca = ca, .cert = cert, .key = key};
    ctx = NULL;
    reason = NULL;
finish:
    BIO_free(key_file);
    EVP_PKEY_free(private_key);
    SSL_CTX_free(ctx);
    ERR_clear_error();
    return reason;
}
