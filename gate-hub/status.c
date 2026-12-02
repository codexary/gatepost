#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "log.h"
#include "prometheus.h"
#include "queue.h"
#include "season.h"
#include "tls.h"
#include <arpa/inet.h>
#include <errno.h>
#include <openssl/evp.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

enum {
    STATUS_STEP_MS = 2000,
    STATUS_CONNECTION_MS = 10000,
    STATUS_TLS_WORKERS = 4,
    STATUS_TLS_QUEUE = 16
};
/* A sender takes one reference, then releases this leaf lock before writing. */
static pthread_mutex_t snapshot_lock = PTHREAD_MUTEX_INITIALIZER;
static season_snapshot *current_snapshot;
season_snapshot *season_snapshot_new(unsigned char *bytes, size_t length) {
    season_snapshot *snapshot = calloc(1, sizeof *snapshot);
    unsigned char digest[32];
    unsigned length_out = 0;
    if (!snapshot || EVP_Digest(bytes, length, digest, &length_out, EVP_sha256(), NULL) != 1 ||
        length_out != sizeof digest) {
        free(snapshot);
        return NULL;
    }
    static const char hex[] = "0123456789abcdef";
    snapshot->etag[0] = '"';
    for (size_t i = 0; i < sizeof digest; ++i) {
        snapshot->etag[1 + i * 2] = hex[digest[i] >> 4];
        snapshot->etag[2 + i * 2] = hex[digest[i] & 15];
    }
    snapshot->etag[65] = '"';
    snapshot->bytes = bytes;
    snapshot->length = length;
    snapshot->installed_at = time(NULL);
    snapshot->references = 1;
    return snapshot;
}
season_snapshot *season_snapshot_acquire(void) {
    pthread_mutex_lock(&snapshot_lock);
    season_snapshot *snapshot = current_snapshot;
    if (snapshot)
        ++snapshot->references;
    pthread_mutex_unlock(&snapshot_lock);
    return snapshot;
}
void season_snapshot_release(season_snapshot *snapshot) {
    if (!snapshot)
        return;
    pthread_mutex_lock(&snapshot_lock);
    int last = --snapshot->references == 0;
    pthread_mutex_unlock(&snapshot_lock);
    if (last) {
        free(snapshot->bytes);
        free(snapshot);
    }
}
season_snapshot *season_snapshot_swap(season_snapshot *snapshot) {
    pthread_mutex_lock(&snapshot_lock);
    season_snapshot *old = current_snapshot;
    current_snapshot = snapshot;
    pthread_mutex_unlock(&snapshot_lock);
    return old;
}
/* Each status worker serves one connection at a time; this is its connection's deadline. */
static _Thread_local long long connection_deadline_ms;
static _Thread_local bool connection_timed_out;
static _Thread_local bool connection_tls_fatal;
static _Thread_local bool connection_reply_complete;
static long long now_ms(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}
/* A step is two seconds without a byte taken or delivered by the kernel. A partial
 * write is progress, so the next call restarts the step. The whole connection,
 * including a TLS handshake or a client trickling bytes, is capped at ten seconds. */
static int arm_deadline(int fd) {
    long long remaining = connection_deadline_ms - now_ms();
    if (remaining <= 0) {
        connection_timed_out = true;
        return -1;
    }
    if (remaining > STATUS_STEP_MS)
        remaining = STATUS_STEP_MS;
    struct timeval timeout = {.tv_sec = (time_t)(remaining / 1000),
                              .tv_usec = (suseconds_t)(remaining % 1000 * 1000)};
    return setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) == 0 &&
                   setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout) == 0
               ? 0
               : -1;
}
static bool timed_out(void) {
    if (errno == EAGAIN || errno == EWOULDBLOCK)
        connection_timed_out = true;
    return connection_timed_out;
}
/* Re-arm before every TLS BIO read or write, including during the handshake. */
static long deadline_io(BIO *bio, int operation, const char *argp, size_t length, int argi,
                        long argl, int ret, size_t *processed) {
    (void)argp;
    (void)length;
    (void)argi;
    (void)argl;
    (void)processed;
    if (operation == BIO_CB_READ || operation == BIO_CB_WRITE) {
        errno = 0;
        if (arm_deadline(BIO_get_fd(bio, NULL)) != 0)
            return -1;
    }
    if ((operation == (BIO_CB_READ | BIO_CB_RETURN) ||
         operation == (BIO_CB_WRITE | BIO_CB_RETURN)) &&
        ret <= 0)
        (void)timed_out();
    return ret;
}
static atomic_uint legacy_connections;
static atomic_uint offline_duplicates;
void status_set_duplicates(unsigned count) { atomic_store(&offline_duplicates, count); }
void status_note_legacy(const struct sockaddr_in *peer) {
    atomic_fetch_add(&legacy_connections, 1);
    char address[INET_ADDRSTRLEN];
    (void)inet_ntop(AF_INET, &peer->sin_addr, address, sizeof address);
    gate_log("WARN", "legacy_protocol", "peer=%s", address);
}
static bool host_allowed(const char *value) {
    const char *names = getenv("GATEPOST_STATUS_HOSTS");
    if (!names || !*names)
        names = "hub.venue.lan,hub.venue.lan:8081,127.0.0.1:8081,localhost:8081";
    for (const char *start = names; *start;) {
        const char *end = strchr(start, ',');
        size_t length = end ? (size_t)(end - start) : strlen(start);
        if (strlen(value) == length && strncmp(value, start, length) == 0)
            return true;
        if (!end)
            break;
        start = end + 1;
    }
    return false;
}
static int write_full(int fd, SSL *tls, const void *data, size_t length) {
    const char *cursor = data;
    while (length) {
        if (arm_deadline(fd) != 0)
            return -1;
        ssize_t count =
            tls ? SSL_write(tls, cursor, (int)length) : send(fd, cursor, length, MSG_NOSIGNAL);
        if (tls && count <= 0) {
            int error = SSL_get_error(tls, (int)count);
            bool expired = timed_out();
            if (!expired && (error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE))
                continue;
            if (!expired && error != SSL_ERROR_ZERO_RETURN)
                connection_tls_fatal = true;
            return -1;
        }
        if (!tls && count < 0 && errno == EINTR)
            continue;
        if (!tls && count < 0)
            (void)timed_out();
        if (count <= 0)
            return -1;
        cursor += count;
        length -= (size_t)count;
    }
    return 0;
}
static int send_reply(int fd, SSL *tls, const char *status, const char *type, const char *extra,
                      const void *body, size_t length) {
    char header[512], date[80];
    time_t now = time(NULL);
    struct tm utc;
    if (now == (time_t)-1 || !gmtime_r(&now, &utc) ||
        !strftime(date, sizeof date, "%a, %d %b %Y %H:%M:%S GMT", &utc))
        return -1;
    int n = snprintf(header, sizeof header,
                     "HTTP/1.1 %s\r\nDate: %s\r\nContent-Type: %s\r\nContent-Length: "
                     "%zu\r\n%sConnection: close\r\n\r\n",
                     status, date, type, length, extra);
    int result = n > 0 && (size_t)n < sizeof header &&
                         write_full(fd, tls, header, (size_t)n) == 0 &&
                         (!length || write_full(fd, tls, body, length) == 0)
                     ? 0
                     : -1;
    if (result == 0)
        connection_reply_complete = true;
    return result;
}
static void serve_tickets(int fd, SSL *tls, const char *matching, const char *range) {
    season_snapshot *snapshot = season_snapshot_acquire();
    if (!snapshot) {
        (void)send_reply(fd, tls, "503 Service Unavailable", "text/plain", "", "unavailable\n", 12);
        prometheus_http("tickets", 503);
        return;
    }
    const char *etag = snapshot->etag;
    char extra[512];
    if (matching && strcmp(matching, etag) == 0) {
        snprintf(extra, sizeof extra, "ETag: %s\r\nAccept-Ranges: bytes\r\n", etag);
        (void)send_reply(fd, tls, "304 Not Modified", "application/octet-stream", extra, NULL, 0);
        prometheus_http("tickets", 304);
        season_snapshot_release(snapshot);
        return;
    }
    off_t start = 0;
    if (range) {
        long long requested = -1;
        char tail;
        if (sscanf(range, "bytes=%lld-%c", &requested, &tail) != 1 || requested < 0) {
            (void)send_reply(fd, tls, "400 Bad Request", "text/plain", "", "bad range\n", 10);
            prometheus_http("tickets", 400);
            season_snapshot_release(snapshot);
            return;
        }
        if ((unsigned long long)requested >= snapshot->length) {
            snprintf(extra, sizeof extra, "Content-Range: bytes */%zu\r\n", snapshot->length);
            (void)send_reply(fd, tls, "416 Range Not Satisfiable", "text/plain", extra, NULL, 0);
            prometheus_http("tickets", 416);
            season_snapshot_release(snapshot);
            return;
        }
        start = (off_t)requested;
    }
    if (range)
        snprintf(extra, sizeof extra,
                 "ETag: %s\r\nX-Content-SHA256: %.64s\r\nAccept-Ranges: bytes\r\n"
                 "Content-Range: bytes %lld-%lld/%lld\r\n",
                 etag, etag + 1, (long long)start, (long long)snapshot->length - 1,
                 (long long)snapshot->length);
    else
        snprintf(extra, sizeof extra,
                 "ETag: %s\r\nX-Content-SHA256: %.64s\r\n"
                 "Accept-Ranges: bytes\r\n",
                 etag, etag + 1);
    char header[512], date[80];
    time_t now = time(NULL);
    struct tm utc;
    if (now == (time_t)-1 || !gmtime_r(&now, &utc) ||
        !strftime(date, sizeof date, "%a, %d %b %Y %H:%M:%S GMT", &utc)) {
        prometheus_http_tickets_incomplete();
        season_snapshot_release(snapshot);
        return;
    }
    int n = snprintf(
        header, sizeof header,
        "HTTP/1.1 %s\r\nDate: %s\r\nContent-Type: application/octet-stream\r\nContent-Length: "
        "%zu\r\n%sConnection: close\r\n\r\n",
        range ? "206 Partial Content" : "200 OK", date, snapshot->length - (size_t)start, extra);
    if (n <= 0 || (size_t)n >= sizeof header || write_full(fd, tls, header, (size_t)n) != 0) {
        prometheus_http_tickets_incomplete();
        season_snapshot_release(snapshot);
        return;
    }
    int sent = 1;
    for (size_t offset = (size_t)start; offset < snapshot->length;) {
        size_t count = snapshot->length - offset;
        if (count > 8192)
            count = 8192;
        if (write_full(fd, tls, snapshot->bytes + offset, count) != 0) {
            sent = 0;
            break;
        }
        offset += count;
    }
    if (sent)
        connection_reply_complete = true;
    if (connection_reply_complete)
        prometheus_http("tickets", range ? 206 : 200);
    else
        prometheus_http_tickets_incomplete();
    season_snapshot_release(snapshot);
}
static bool metrics_peer_allowed(const struct sockaddr_in *peer) {
    uint32_t address = ntohl(peer->sin_addr.s_addr);
    if ((address >> 24) == 127)
        return true;
    const char *prefix = getenv("GATEPOST_STAFF_PREFIX");
    if (!prefix)
        return false;
    char ip[INET_ADDRSTRLEN];
    return inet_ntop(AF_INET, &peer->sin_addr, ip, sizeof ip) &&
           strncmp(ip, prefix, strlen(prefix)) == 0;
}
static void serve_metrics(int fd, SSL *tls, const struct sockaddr_in *peer) {
    if (!metrics_peer_allowed(peer)) {
        (void)send_reply(fd, tls, "403 Forbidden", "text/plain", "", "forbidden\n", 10);
        return;
    }
    season_snapshot *snapshot = season_snapshot_acquire();
    if (!snapshot) {
        (void)send_reply(fd, tls, "503 Service Unavailable", "text/plain", "", "unavailable\n", 12);
        return;
    }
    time_t now = time(NULL);
    double age = now >= snapshot->installed_at ? difftime(now, snapshot->installed_at) : 0;
    char version[65];
    memcpy(version, snapshot->etag + 1, 64);
    version[64] = 0;
    char *body = NULL;
    size_t length = 0;
    if (prometheus_render(version, age, &body, &length) == 0) {
        (void)send_reply(fd, tls, "200 OK", "text/plain; version=0.0.4; charset=utf-8", "", body,
                         length);
        free(body);
    }
    season_snapshot_release(snapshot);
}
static void serve_status(int fd, SSL *tls, bool tickets_tls_only, const char *tls_server_name,
                         const struct sockaddr_in *peer) {
    char request[2048] = {0};
    size_t used = 0;
    while (used + 1 < sizeof request) {
        if (arm_deadline(fd) != 0)
            return;
        ssize_t n = tls ? SSL_read(tls, request + used, (int)(sizeof request - used - 1))
                        : recv(fd, request + used, sizeof request - used - 1, 0);
        if (tls && n <= 0) {
            int error = SSL_get_error(tls, (int)n);
            bool expired = timed_out();
            if (!expired && (error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE))
                continue;
            if (!expired && error != SSL_ERROR_ZERO_RETURN)
                connection_tls_fatal = true;
            return;
        }
        if (!tls && n < 0 && errno == EINTR)
            continue;
        if (!tls && n < 0)
            (void)timed_out();
        if (n <= 0)
            return;
        used += (size_t)n;
        if (strstr(request, "\r\n\r\n"))
            break;
    }
    if (!strstr(request, "\r\n\r\n"))
        return;
    char *line = strstr(request, "\r\n");
    if (!line)
        return;
    *line = 0;
    char *headers = line + 2;
    int hosts = 0;
    bool valid_host = false;
    char *matching = NULL, *range = NULL;
    for (char *p = headers; *p && !(p[0] == '\r' && p[1] == '\n');) {
        char *end = strstr(p, "\r\n");
        if (!end)
            return;
        *end = 0;
        if (strncasecmp(p, "Host:", 5) == 0) {
            char *value = p + 5;
            while (*value == ' ' || *value == '\t')
                ++value;
            ++hosts;
            size_t name_length = tls ? strlen(tls_server_name) : 0;
            valid_host = tls ? (strcmp(value, tls_server_name) == 0 ||
                                (strncmp(value, tls_server_name, name_length) == 0 &&
                                 strcmp(value + name_length, ":8444") == 0))
                             : host_allowed(value);
        } else if (strncasecmp(p, "If-None-Match:", 14) == 0) {
            matching = p + 14;
            while (*matching == ' ')
                ++matching;
        } else if (strncasecmp(p, "Range:", 6) == 0) {
            range = p + 6;
            while (*range == ' ')
                ++range;
        }
        p = end + 2;
    }
    if (hosts != 1 || !valid_host) {
        (void)send_reply(fd, tls, "400 Bad Request", "text/plain", "", "bad request\n", 12);
        prometheus_http("other", 400);
    } else if (strcmp(request, "GET /metrics HTTP/1.1") == 0)
        serve_metrics(fd, tls, peer);
    else if (strcmp(request, "GET /status HTTP/1.1") == 0) {
        char body[128];
        int n =
            snprintf(body, sizeof body,
                     "{\"status\":\"ok\",\"legacy_connections\":%u,\"offline_duplicates\":%u}\n",
                     atomic_load(&legacy_connections), atomic_load(&offline_duplicates));
        if (n > 0 && (size_t)n < sizeof body)
            (void)send_reply(fd, tls, "200 OK", "application/json", "", body, (size_t)n);
        prometheus_http("health", 200);
    } else if (strcmp(request, "GET /tickets HTTP/1.1") == 0) {
        if (tickets_tls_only) {
            (void)send_reply(fd, tls, "404 Not Found", "text/plain", "", "not found\n", 10);
            prometheus_http("tickets", 404);
        } else
            serve_tickets(fd, tls, matching, range);
    } else if (strncmp(request, "GET ", 4) == 0) {
        (void)send_reply(fd, tls, "404 Not Found", "text/plain", "", "not found\n", 10);
        prometheus_http("other", 404);
    } else {
        (void)send_reply(fd, tls, "405 Method Not Allowed", "text/plain", "",
                         "method not allowed\n", 19);
        prometheus_http("other", 405);
    }
}
typedef struct {
    SSL_CTX *context;
    const char *tls_server_name;
    unsigned short port;
    bool tickets_tls_only;
    queue work;
} status_listener;
static status_listener plain_listener = {.port = 8081};
static status_listener tls_listener = {.port = 8444};

static void serve_connection(status_listener *settings, accepted_client accepted) {
    int fd = accepted.fd;
    struct sockaddr_in peer = accepted.address;
    SSL_CTX *context = settings->context;
    long long started = now_ms();
    connection_deadline_ms = started + STATUS_CONNECTION_MS;
    connection_timed_out = false;
    connection_tls_fatal = false;
    connection_reply_complete = false;
    char address[INET_ADDRSTRLEN];
    (void)inet_ntop(AF_INET, &peer.sin_addr, address, sizeof address);
    char gate_id[64];
    const char *reason = NULL;
    SSL *tls = context ? hub_tls_accept(context, fd, gate_id, deadline_io, 0, &reason) : NULL;
    if (context && !tls) {
        /* A handshake that ran out of time is logged once below, as a timeout. */
        if (!connection_timed_out) {
            hub_tls_failure_note(1, &peer, reason);
            long long remaining = connection_deadline_ms - now_ms();
            if (remaining > 0)
                hub_tls_linger_rejected(fd, remaining < HUB_TLS_REJECT_LINGER_MS
                                                ? (int)remaining
                                                : HUB_TLS_REJECT_LINGER_MS);
        } else
            prometheus_tls_failure(1, "timeout");
    } else {
        if (tls)
            hub_tls_success_note(1, &peer);
        serve_status(fd, tls, settings->tickets_tls_only, settings->tls_server_name, &peer);
    }
    bool timed_out_before_close = connection_timed_out;
    if (tls && connection_reply_complete && !timed_out_before_close && !connection_tls_fatal) {
        /* A failed close_notify cannot turn a complete reply into a timeout. */
        (void)SSL_shutdown(tls);
    }
    if (timed_out_before_close) {
        gate_log("WARN", "status_client", "state=timeout peer=%s held_ms=%lld", address,
                 now_ms() - started);
    }
    SSL_free(tls);
    if (close(fd) != 0)
        gate_log_errno("status_close");
}

static void *status_worker(void *argument) {
    status_listener *settings = argument;
    for (;;) {
        accepted_client accepted;
        if (queue_get(&settings->work, &accepted) < 0)
            break;
        serve_connection(settings, accepted);
    }
    SSL_CTX_free(settings->context);
    return NULL;
}

static void *status_loop(void *argument) {
    status_listener *settings = argument;
    SSL_CTX *context = settings->context;
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0)
        goto done;
    int reuse = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) != 0) {
        close(listener);
        goto done;
    }
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons(settings->port)};
    const char *bind_ip = getenv("GATEPOST_STATUS_BIND");
    if (bind_ip && inet_pton(AF_INET, bind_ip, &address.sin_addr) != 1) {
        close(listener);
        goto done;
    }
    if (!bind_ip)
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(listener, (struct sockaddr *)&address, sizeof address) != 0 ||
        listen(listener, 16) != 0) {
        close(listener);
        goto done;
    }
    if (context)
        gate_log("INFO", "ticket_listener", "port=8444 state=tls");
    if (context) {
        if (queue_init(&settings->work, STATUS_TLS_QUEUE, NULL) != 0) {
            gate_log_errno("status_queue_init");
            close(listener);
            goto done;
        }
        for (int i = 0; i < STATUS_TLS_WORKERS; ++i) {
            if (SSL_CTX_up_ref(context) != 1) {
                close(listener);
                goto done;
            }
            pthread_t worker;
            int rc = pthread_create(&worker, NULL, status_worker, settings);
            if (rc) {
                SSL_CTX_free(context);
                errno = rc;
                gate_log_errno("pthread_create");
                close(listener);
                goto done;
            }
            rc = pthread_detach(worker);
            if (rc) {
                errno = rc;
                gate_log_errno("pthread_detach");
                close(listener);
                goto done;
            }
        }
    }
    long long last_full_log = 0;
    for (;;) {
        struct sockaddr_in peer = {0};
        socklen_t peer_length = sizeof peer;
        int fd = accept(listener, (struct sockaddr *)&peer, &peer_length);
        if (fd < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        accepted_client accepted = {.fd = fd, .address = peer};
        if (!context) {
            serve_connection(settings, accepted);
            continue;
        }
        int result = queue_try_put(&settings->work, accepted);
        if (result == 1) {
            (void)close(fd);
            prometheus_status_queue_full();
            long long now = now_ms();
            if (now - last_full_log >= 1000) {
                char address[INET_ADDRSTRLEN];
                (void)inet_ntop(AF_INET, &peer.sin_addr, address, sizeof address);
                gate_log("WARN", "status_queue", "state=full peer=%s", address);
                last_full_log = now;
            }
        } else if (result != 0) {
            (void)close(fd);
            break;
        }
    }
    if (close(listener) != 0)
        gate_log_errno("status_listener_close");
done:
    SSL_CTX_free(context);
    return NULL;
}
static int start_listener(status_listener *settings) {
    if (settings->context && SSL_CTX_up_ref(settings->context) != 1)
        return -1;
    pthread_t thread;
    int rc = pthread_create(&thread, NULL, status_loop, settings);
    if (rc) {
        SSL_CTX_free(settings->context);
        errno = rc;
        return -1;
    }
    rc = pthread_detach(thread);
    if (rc) {
        errno = rc;
        return -1;
    }
    return 0;
}
int status_start(SSL_CTX *context, const char *tls_server_name) {
    plain_listener.tickets_tls_only = context != NULL;
    if (start_listener(&plain_listener) != 0)
        return -1;
    if (context) {
        tls_listener.context = context;
        tls_listener.tls_server_name = tls_server_name;
        if (start_listener(&tls_listener) != 0)
            return -1;
    }
    return 0;
}
