#define _POSIX_C_SOURCE 200809L
#include "tls.h"
#include "log.h"
#include "prometheus.h"
#include "ticket_signature.h"
#include "tls_verify_reason.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/sslerr.h>
#include <openssl/x509v3.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>

enum { FAILURE_PEERS = 64 };
typedef struct {
    uint32_t address;
    const char *reason;
    unsigned long long seen;
    int occupied;
} failure_peer;
typedef struct {
    pthread_mutex_t mutex;
    failure_peer peers[FAILURE_PEERS];
    unsigned long long sequence;
} failure_table;
static failure_table failure_tables[2] = {{.mutex = PTHREAD_MUTEX_INITIALIZER},
                                          {.mutex = PTHREAD_MUTEX_INITIALIZER}};

const char *hub_tls_failure_reason(SSL *tls, int invalid_identity) {
    if (tls) {
        const char *verify = gate_tls_verify_reason(SSL_get_verify_result(tls));
        if (verify)
            return verify;
    }
    if (invalid_identity)
        return "certificate_invalid";
    unsigned long error = ERR_peek_last_error();
    if (ERR_GET_LIB(error) == ERR_LIB_SSL) {
        int code = ERR_GET_REASON(error);
        if (code == SSL_R_PEER_DID_NOT_RETURN_A_CERTIFICATE)
            return "no_certificate";
        if (gate_tls_received_alert())
            return "rejected_by_peer";
    }
    return "protocol";
}

void hub_tls_failure_note(int status_listener, const struct sockaddr_in *peer, const char *reason) {
    failure_table *table = &failure_tables[status_listener ? 1 : 0];
    prometheus_tls_failure(status_listener, reason);
    if (pthread_mutex_lock(&table->mutex) != 0)
        return;
    size_t slot = FAILURE_PEERS;
    size_t oldest = 0;
    for (size_t i = 0; i < FAILURE_PEERS; ++i) {
        if (table->peers[i].occupied && table->peers[i].address == peer->sin_addr.s_addr) {
            slot = i;
            break;
        }
        if (!table->peers[i].occupied && slot == FAILURE_PEERS)
            slot = i;
        if (table->peers[i].seen < table->peers[oldest].seen)
            oldest = i;
    }
    if (slot == FAILURE_PEERS)
        slot = oldest;
    failure_peer *entry = &table->peers[slot];
    int changed = !entry->occupied || entry->address != peer->sin_addr.s_addr ||
                  strcmp(entry->reason, reason) != 0;
    entry->address = peer->sin_addr.s_addr;
    entry->reason = reason;
    entry->occupied = 1;
    entry->seen = ++table->sequence;
    if (changed) {
        char address[INET_ADDRSTRLEN];
        (void)inet_ntop(AF_INET, &peer->sin_addr, address, sizeof address);
        if (status_listener)
            gate_log("WARN", "status_client", "state=handshake_failed reason=%s peer=%s", reason,
                     address);
        else if (strcmp(reason, "timeout") == 0)
            gate_log("WARN", "tls_handshake", "state=timeout peer=%s", address);
        else
            gate_log("WARN", "tls_handshake", "state=failed reason=%s peer=%s", reason, address);
    }
    pthread_mutex_unlock(&table->mutex);
}

void hub_tls_success_note(int status_listener, const struct sockaddr_in *peer) {
    failure_table *table = &failure_tables[status_listener ? 1 : 0];
    if (pthread_mutex_lock(&table->mutex) != 0)
        return;
    for (size_t i = 0; i < FAILURE_PEERS; ++i)
        if (table->peers[i].occupied && table->peers[i].address == peer->sin_addr.s_addr) {
            table->peers[i].occupied = 0;
            break;
        }
    pthread_mutex_unlock(&table->mutex);
}

static long long now_ms(void) {
    struct timespec value;
    if (clock_gettime(CLOCK_MONOTONIC, &value) != 0)
        return -1;
    return (long long)value.tv_sec * 1000 + value.tv_nsec / 1000000;
}

static int before_deadline(long long deadline) {
    if (now_ms() < deadline)
        return 1;
    errno = ETIMEDOUT;
    return 0;
}

static int wait_fd(int fd, short events, long long deadline) {
    for (;;) {
        long long remaining = deadline - now_ms();
        if (remaining <= 0) {
            errno = ETIMEDOUT;
            return -1;
        }
        struct pollfd item = {.fd = fd, .events = events};
        int result = poll(&item, 1, (int)remaining);
        if (result > 0)
            return 0;
        if (result == 0) {
            errno = ETIMEDOUT;
            return -1;
        }
        if (errno != EINTR)
            return -1;
    }
}

/* Retry only when OpenSSL asks for socket readiness. */
static int tls_retry(SSL *tls, int result, long long deadline, int *tls_error) {
    *tls_error = SSL_get_error(tls, result);
    if (!before_deadline(deadline)) {
        *tls_error = SSL_ERROR_SYSCALL;
        return -1;
    }
    if (*tls_error != SSL_ERROR_WANT_READ && *tls_error != SSL_ERROR_WANT_WRITE) {
        errno = EIO;
        return -1;
    }
    if (wait_fd(SSL_get_fd(tls), *tls_error == SSL_ERROR_WANT_READ ? POLLIN : POLLOUT, deadline) !=
        0) {
        *tls_error = SSL_ERROR_SYSCALL;
        return -1;
    }
    return 0;
}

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

static int verify_client(int verified, X509_STORE_CTX *store) {
    if (!verified || X509_STORE_CTX_get_error_depth(store) != 0)
        return verified;
    char gate_id[64];
    if (certificate_gate_id(X509_STORE_CTX_get_current_cert(store), gate_id) == 0)
        return 1;
    X509_STORE_CTX_set_error(store, X509_V_ERR_APPLICATION_VERIFICATION);
    return 0;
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

const char *hub_tls_configure(SSL_CTX **context) {
    const char *ca = getenv("GATEPOST_TLS_CA");
    const char *cert = getenv("GATEPOST_TLS_CERT");
    const char *key = getenv("GATEPOST_TLS_KEY");
    *context = NULL;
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
    SSL_CTX *ctx = SSL_CTX_new(TLS_server_method());
    EVP_PKEY *private_key = NULL;
    BIO *key_file = NULL;
    if (!ctx)
        goto finish;
    if (SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION) != 1 ||
        SSL_CTX_set_max_proto_version(ctx, TLS1_3_VERSION) != 1 ||
        SSL_CTX_set_num_tickets(ctx, 0) != 1 || SSL_CTX_load_verify_locations(ctx, ca, NULL) != 1 ||
        SSL_CTX_use_certificate_chain_file(ctx, cert) != 1 ||
        SSL_CTX_set_purpose(ctx, X509_PURPOSE_SSL_CLIENT) != 1)
        goto finish;
    /* The setter returns the previous mode, so verify the new mode separately. */
    SSL_CTX_set_session_cache_mode(ctx, SSL_SESS_CACHE_OFF);
    if (SSL_CTX_get_session_cache_mode(ctx) != SSL_SESS_CACHE_OFF)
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
    gate_tls_log_own_certificate(ctx);
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, verify_client);
    *context = ctx;
    ctx = NULL;
    reason = NULL;
finish:
    BIO_free(key_file);
    EVP_PKEY_free(private_key);
    SSL_CTX_free(ctx);
    ERR_clear_error();
    return reason;
}

SSL *hub_tls_accept(SSL_CTX *context, int fd, char gate_id[64], BIO_callback_fn_ex callback,
                    int timeout_ms, const char **failure_reason) {
    long long deadline = timeout_ms > 0 ? now_ms() + timeout_ms : 0;
    int timed_out = 0;
    int invalid_identity = 0;
    *failure_reason = NULL;
    SSL *tls = SSL_new(context);
    X509 *cert = NULL;
    if (timeout_ms > 0) {
        int flags = fcntl(fd, F_GETFL);
        if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) != 0)
            goto fail;
    }
    if (!tls || SSL_set_fd(tls, fd) != 1)
        goto fail;
    if (callback)
        BIO_set_callback_ex(SSL_get_rbio(tls), callback);
    if (timeout_ms > 0) {
        for (;;) {
            if (!before_deadline(deadline)) {
                timed_out = 1;
                goto fail;
            }
            ERR_clear_error();
            int result = SSL_accept(tls);
            if (result == 1) {
                if (!before_deadline(deadline)) {
                    timed_out = 1;
                    goto fail;
                }
                break;
            }
            int tls_error;
            if (tls_retry(tls, result, deadline, &tls_error) != 0) {
                timed_out = errno == ETIMEDOUT;
                goto fail;
            }
        }
    } else if (SSL_accept(tls) != 1)
        goto fail;
    if (SSL_get_verify_result(tls) != X509_V_OK)
        goto fail;
    cert = SSL_get1_peer_certificate(tls);
    if (!cert || certificate_gate_id(cert, gate_id) != 0) {
        invalid_identity = 1;
        goto fail;
    }
    if (timeout_ms > 0 && !before_deadline(deadline)) {
        timed_out = 1;
        goto fail;
    }
    X509_free(cert);
    return tls;
fail:
    *failure_reason = timed_out ? "timeout" : hub_tls_failure_reason(tls, invalid_identity);
    X509_free(cert);
    SSL_free(tls);
    ERR_clear_error();
    return NULL;
}

/* With TLS 1.3 the hub can reject a client certificate before it has read the
   client's whole flight. Closing with those bytes unread sends a reset, and a
   client that sees the reset before reading loses the alert that names the
   rejection. Send FIN after the alert and discard input until the client closes. */
void hub_tls_linger_rejected(int fd, int linger_ms) {
    long long deadline = now_ms() + linger_ms;
    if (shutdown(fd, SHUT_WR) != 0)
        return;
    unsigned char discard[4096];
    while (before_deadline(deadline)) {
        ssize_t count = recv(fd, discard, sizeof discard, MSG_DONTWAIT);
        if (count > 0)
            continue;
        if (count == 0)
            return;
        if (errno == EINTR)
            continue;
        if ((errno != EAGAIN && errno != EWOULDBLOCK) || wait_fd(fd, POLLIN, deadline) != 0)
            return;
    }
}

int hub_tls_receive(SSL *tls, gate_frame_reader *reader, gate_message *message, int *tls_error,
                    int timeout_ms) {
    long long deadline = now_ms() + timeout_ms;
    *tls_error = SSL_ERROR_NONE;
    for (;;) {
        if (!before_deadline(deadline)) {
            *tls_error = SSL_ERROR_SYSCALL;
            return -1;
        }
        unsigned char byte;
        ERR_clear_error();
        int count = SSL_read(tls, &byte, 1);
        if (count != 1) {
            if (tls_retry(tls, count, deadline, tls_error) == 0)
                continue;
            return -1;
        }
        if (!before_deadline(deadline)) {
            *tls_error = SSL_ERROR_SYSCALL;
            return -1;
        }
        size_t consumed = 0;
        int result = gate_frame_feed(reader, &byte, 1, &consumed, message);
        if (result < 0)
            return -1;
        if (result == 1)
            return 0;
    }
}

int hub_tls_send(SSL *tls, const gate_message *message, int *tls_error, int timeout_ms) {
    long long deadline = now_ms() + timeout_ms;
    *tls_error = SSL_ERROR_NONE;
    unsigned char wire[GATE_WIRE_HEADER + GATE_WIRE_MAX];
    size_t length = 0;
    if (gate_frame_encode(message, wire, sizeof wire, &length) != 0)
        return -1;
    size_t sent = 0;
    while (sent < length) {
        if (!before_deadline(deadline)) {
            *tls_error = SSL_ERROR_SYSCALL;
            return -1;
        }
        ERR_clear_error();
        int count = SSL_write(tls, wire + sent, (int)(length - sent));
        if (count <= 0) {
            if (tls_retry(tls, count, deadline, tls_error) == 0)
                continue;
            return -1;
        }
        if (!before_deadline(deadline)) {
            *tls_error = SSL_ERROR_SYSCALL;
            return -1;
        }
        sent += (size_t)count;
    }
    return 0;
}
