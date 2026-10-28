#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "hub.h"
#include "log.h"
#include "protocol_io.h"
#include "ticket_sync.h"
#include "tickets.h"
#include "tls.h"
#include "tls_verify_reason.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <openssl/err.h>
#include <poll.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static long long now_ms(void) {
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time) != 0)
        return 0;
    return (long long)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

int hub_parse(const char *text, hub_endpoint *endpoint) {
    if (!text || !endpoint)
        return -1;
    const char *colon = strrchr(text, ':');
    if (!colon || colon == text || colon - text >= (ptrdiff_t)sizeof endpoint->host ||
        memchr(text, ':', (size_t)(colon - text)))
        return -1;
    char *end = NULL;
    errno = 0;
    long port = strtol(colon + 1, &end, 10);
    if (errno || !end || *end || port < 1 || port > 65535)
        return -1;
    *endpoint = (hub_endpoint){0};
    memcpy(endpoint->host, text, (size_t)(colon - text));
    endpoint->port = (uint16_t)port;
    return 0;
}

typedef struct {
    struct sockaddr_storage addresses[HUB_ADDR_MAX];
    socklen_t lengths[HUB_ADDR_MAX];
    int count;
} address_update;

static int resolve_one(const hub_endpoint *endpoint, const char *port, address_update *update) {
    struct addrinfo hints = {.ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM};
    struct addrinfo *resolved = NULL;
    if (getaddrinfo(endpoint->host, port, &hints, &resolved) != 0)
        return -1;
    *update = (address_update){0};
    for (struct addrinfo *it = resolved; it && update->count < HUB_ADDR_MAX; it = it->ai_next) {
        if (it->ai_addrlen > sizeof update->addresses[0])
            continue;
        memcpy(&update->addresses[update->count], it->ai_addr, it->ai_addrlen);
        update->lengths[update->count] = it->ai_addrlen;
        ++update->count;
    }
    freeaddrinfo(resolved);
    return update->count ? 0 : -1;
}

static void resolve_loop(const hub_endpoint *endpoint, int output) {
    char port[6];
    if (snprintf(port, sizeof port, "%u", endpoint->port) < 0)
        return;
    int resolution_failed = 0;
    for (;;) {
        int query[2];
        if (pipe2(query, O_NONBLOCK | O_CLOEXEC) != 0)
            break;
        pid_t worker = fork();
        if (worker < 0) {
            close(query[0]);
            close(query[1]);
            break;
        }
        if (worker == 0) {
            close(output);
            close(query[0]);
            // The timer also ends the lookup if its supervising resolver exits.
            struct itimerval timer = {
                .it_value = {.tv_usec = (suseconds_t)HUB_RESOLVE_DEADLINE_MS * 1000}};
            if (setitimer(ITIMER_REAL, &timer, NULL) != 0)
                _exit(1);
            address_update update;
            int result = resolve_one(endpoint, port, &update);
            if (result == 0 && write(query[1], &update, sizeof update) == sizeof update)
                _exit(0);
            _exit(1);
        }
        close(query[1]);
        struct pollfd wait = {.fd = query[0], .events = POLLIN};
        int ready = poll(&wait, 1, HUB_RESOLVE_DEADLINE_MS);
        address_update update;
        ssize_t received = ready > 0 ? read(query[0], &update, sizeof update) : -1;
        int output_failed = 0;
        if (received == sizeof update) {
            if (resolution_failed)
                gate_log("INFO", "hub_resolver", "host=%s state=resolved", endpoint->host);
            resolution_failed = 0;
            ssize_t sent = write(output, &update, sizeof update);
            if (sent != sizeof update && !(sent < 0 && errno == EAGAIN))
                output_failed = 1;
        } else {
            if (!resolution_failed)
                gate_log("WARN", "hub_resolver", "host=%s state=failed", endpoint->host);
            resolution_failed = 1;
        }
        (void)kill(worker, SIGKILL);
        int status;
        while (waitpid(worker, &status, 0) < 0 && errno == EINTR) {
        }
        close(query[0]);
        if (output_failed)
            break;
        struct timespec pause = {.tv_sec = 1};
        while (nanosleep(&pause, &pause) < 0 && errno == EINTR) {
        }
    }
}

int hub_start(hub_endpoint *endpoint) {
    endpoint->resolver_fd = -1;
    endpoint->resolver_pid = -1;
    endpoint->count = 0;
    struct sockaddr_in numeric = {.sin_family = AF_INET};
    numeric.sin_port = htons(endpoint->port);
    if (inet_pton(AF_INET, endpoint->host, &numeric.sin_addr) == 1) {
        memcpy(&endpoint->addresses[0], &numeric, sizeof numeric);
        endpoint->lengths[0] = sizeof numeric;
        endpoint->count = 1;
    }
    int channel[2];
    if (pipe2(channel, O_NONBLOCK | O_CLOEXEC) != 0)
        return -1;
    pid_t child = fork();
    if (child < 0) {
        close(channel[0]);
        close(channel[1]);
        return -1;
    }
    if (child == 0) {
        close(channel[0]);
        sodium_memzero(endpoint->mac_key, sizeof endpoint->mac_key);
        SSL_CTX_free(endpoint->tls_context);
        endpoint->tls_context = NULL;
        resolve_loop(endpoint, channel[1]);
        _exit(0);
    }
    close(channel[1]);
    endpoint->resolver_fd = channel[0];
    endpoint->resolver_pid = child;
    return 0;
}

void hub_stop(hub_endpoint *endpoint) {
    sodium_memzero(endpoint->mac_key, sizeof endpoint->mac_key);
    endpoint->mac_enabled = 0;
    SSL_CTX_free(endpoint->tls_context);
    endpoint->tls_context = NULL;
    if (endpoint->resolver_fd >= 0)
        (void)close(endpoint->resolver_fd);
    if (endpoint->resolver_pid > 0) {
        (void)kill(endpoint->resolver_pid, SIGTERM);
        int status;
        while (waitpid(endpoint->resolver_pid, &status, 0) < 0 && errno == EINTR) {
        }
    }
}

void hub_log_link(hub_endpoint *endpoint, int connected) {
    int state = connected ? 1 : -1;
    const char *reason = connected ? NULL : endpoint->last_reason;
    if (!connected && !reason)
        reason = "timeout";
    if (endpoint->link_state == state &&
        (connected || (endpoint->logged_reason && !strcmp(endpoint->logged_reason, reason))))
        return;
    if (connected)
        gate_log("INFO", "hub_link", "gate=%s state=online", endpoint->gate_id);
    else
        gate_log("WARN", "hub_link", "gate=%s state=offline reason=%s", endpoint->gate_id, reason);
    endpoint->link_state = state;
    endpoint->logged_reason = reason;
}

static int wait_fd(int fd, short events, long long deadline) {
    for (;;) {
        long long remaining = deadline - now_ms();
        if (remaining <= 0) {
            errno = ETIMEDOUT;
            return -1;
        }
        struct pollfd item = {.fd = fd, .events = events};
        int ready = poll(&item, 1, (int)remaining);
        if (ready > 0)
            return 0;
        if (ready < 0 && errno == EINTR)
            continue;
        if (ready == 0)
            errno = ETIMEDOUT;
        return -1;
    }
}

static int connect_one(const struct sockaddr_storage *address, socklen_t length,
                       long long deadline) {
    int fd = socket(address->ss_family, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return -1;
    int connected = connect(fd, (const struct sockaddr *)address, length);
    if (connected < 0 && errno == EINPROGRESS) {
        if (wait_fd(fd, POLLOUT, deadline) == 0) {
            int error = 0;
            socklen_t length = sizeof error;
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) == 0) {
                if (!error)
                    connected = 0;
                else
                    errno = error;
            }
        }
    }
    if (connected == 0) {
        int enabled = 1;
        (void)setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &enabled, sizeof enabled);
        return fd;
    }
    close(fd);
    return -1;
}

static int hub_connect(hub_endpoint *endpoint, long long deadline) {
    address_update update;
    while (read(endpoint->resolver_fd, &update, sizeof update) == sizeof update) {
        memcpy(endpoint->addresses, update.addresses,
               (size_t)update.count * sizeof update.addresses[0]);
        memcpy(endpoint->lengths, update.lengths, (size_t)update.count * sizeof update.lengths[0]);
        endpoint->count = update.count;
    }
    int fd = -1;
    for (int i = 0; i < endpoint->count && fd < 0; ++i)
        fd = connect_one(&endpoint->addresses[i], endpoint->lengths[i], deadline);
    if (fd < 0)
        endpoint->last_reason = endpoint->count == 0    ? "resolver"
                                : errno == ECONNREFUSED ? "refused"
                                                        : "timeout";
    else
        endpoint->last_reason = "timeout";
    return fd;
}

typedef struct {
    int fd;
    SSL *tls;
} hub_connection;

static int before_deadline(long long deadline) {
    if (now_ms() < deadline)
        return 1;
    errno = ETIMEDOUT;
    return 0;
}

static int tls_retry(SSL *tls, int result, long long deadline) {
    int error = SSL_get_error(tls, result);
    if (!before_deadline(deadline))
        return -1;
    if (error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE)
        return wait_fd(SSL_get_fd(tls), error == SSL_ERROR_WANT_READ ? POLLIN : POLLOUT, deadline);
    errno = EIO;
    return -1;
}

static void connection_close(hub_connection *connection) {
    /* Closing must not start another exchange beyond the RPC deadline.
       One non-blocking shutdown attempts close_notify without retrying or
       waiting for the hub's close_notify. */
    if (connection->tls)
        (void)SSL_shutdown(connection->tls);
    SSL_free(connection->tls);
    close(connection->fd);
}

static int connection_open(hub_endpoint *endpoint, hub_connection *connection, long long deadline) {
    *connection = (hub_connection){.fd = hub_connect(endpoint, deadline)};
    if (connection->fd < 0)
        return -1;
    if (!endpoint->tls_context)
        return 0;
    errno = EIO;
    connection->tls = SSL_new(endpoint->tls_context);
    if (!connection->tls || SSL_set_fd(connection->tls, connection->fd) != 1 ||
        SSL_set_tlsext_host_name(connection->tls, HUB_SERVICE_NAME) != 1 ||
        SSL_set1_host(connection->tls, HUB_SERVICE_NAME) != 1)
        goto fail;
    while (before_deadline(deadline)) {
        ERR_clear_error();
        int result = SSL_connect(connection->tls);
        if (result == 1 && before_deadline(deadline))
            return 0;
        if (tls_retry(connection->tls, result, deadline) != 0)
            break;
    }
fail : {
    int timed_out = errno == ETIMEDOUT;
    const char *verify =
        connection->tls ? gate_tls_verify_reason(SSL_get_verify_result(connection->tls)) : NULL;
    endpoint->last_reason = timed_out                   ? "timeout"
                            : verify                    ? verify
                            : gate_tls_received_alert() ? "rejected_by_peer"
                                                        : "tls_handshake";
    connection_close(connection);
    ERR_clear_error();
    return -1;
}
}

static int tls_transfer(SSL *tls, unsigned char *bytes, int length, int writing,
                        long long deadline) {
    while (before_deadline(deadline)) {
        ERR_clear_error();
        int result = writing ? SSL_write(tls, bytes, length) : SSL_read(tls, bytes, length);
        if (result > 0)
            return before_deadline(deadline) ? result : -1;
        if (tls_retry(tls, result, deadline) != 0)
            break;
    }
    return -1;
}

static int tls_rpc(SSL *tls, gate_frame_reader *reader, const gate_message *request,
                   gate_message *reply, long long deadline) {
    unsigned char wire[GATE_WIRE_HEADER + GATE_WIRE_MAX];
    size_t length = 0;
    if (gate_frame_encode(request, wire, sizeof wire, &length) != 0)
        return -1;
    for (size_t sent = 0; sent < length;) {
        int count = tls_transfer(tls, wire + sent, (int)(length - sent), 1, deadline);
        if (count < 0)
            return -1;
        sent += (size_t)count;
    }
    for (;;) {
        unsigned char byte;
        if (tls_transfer(tls, &byte, 1, 0, deadline) != 1)
            return -1;
        size_t consumed = 0;
        int result = gate_frame_feed(reader, &byte, 1, &consumed, reply);
        if (result < 0)
            return -1;
        if (result == 1)
            return reply->request_id == request->request_id ? 0 : -1;
    }
}

static int one_rpc(hub_endpoint *endpoint, const hub_connection *connection,
                   gate_frame_reader *reader, const gate_message *request, gate_message *reply,
                   long long deadline) {
    if (connection->tls) {
        int result = tls_rpc(connection->tls, reader, request, reply, deadline);
        if (result != 0 && gate_tls_received_alert())
            endpoint->last_reason = "rejected_by_peer";
        return result;
    }
    int fd = connection->fd;
    long long remaining = deadline - now_ms();
    if (remaining <= 0 || gate_send_message(fd, request, (int)remaining) != 0)
        return -1;
    remaining = deadline - now_ms();
    if (remaining <= 0 || gate_recv_message(fd, reader, reply, (int)remaining) != 0)
        return -1;
    return reply->request_id == request->request_id ? 0 : -1;
}

static int authenticated_payload(const hub_endpoint *endpoint, const char *barcode, char *out,
                                 size_t capacity) {
    if (!barcode || !*barcode || strlen(barcode) > GATE_BARCODE_MAX)
        return -1;
    if (!endpoint->mac_enabled) {
        int length = snprintf(out, capacity, "%s", barcode);
        return length < 0 || (size_t)length >= capacity ? -1 : length;
    }
    uint64_t sequence;
    do {
        randombytes_buf(&sequence, sizeof sequence);
    } while (!sequence);
    unsigned char mac[crypto_auth_hmacsha256_BYTES];
    if (gate_scan_mac(endpoint->gate_id, sequence, barcode, endpoint->mac_key, mac) != 0)
        return -1;
    char hex[crypto_auth_hmacsha256_BYTES * 2 + 1];
    sodium_bin2hex(hex, sizeof hex, mac, sizeof mac);
    int length =
        snprintf(out, capacity, "%s|%" PRIu64 "|%s|%s", endpoint->gate_id, sequence, hex, barcode);
    sodium_memzero(mac, sizeof mac);
    sodium_memzero(hex, sizeof hex);
    return length < 0 || (size_t)length >= capacity ? -1 : length;
}

int hub_scan(hub_endpoint *endpoint, const char *barcode) {
    char payload[GATE_WIRE_MAX];
    int length = authenticated_payload(endpoint, barcode, payload, sizeof payload);
    if (length <= 0)
        return -1;
    long long deadline = now_ms() + HUB_SCAN_DEADLINE_MS;
    hub_connection connection;
    if (connection_open(endpoint, &connection, deadline) != 0)
        return -1;
    gate_frame_reader reader = {0};
    size_t gate_length = strlen(endpoint->gate_id);
    if (!gate_length || gate_length > 63) {
        connection_close(&connection);
        return -1;
    }
    gate_message hello = {.version = GATE_WIRE_VERSION,
                          .type = GATE_HELLO,
                          .request_id = 1,
                          .length = (uint16_t)gate_length};
    memcpy(hello.payload, endpoint->gate_id, gate_length);
    gate_message reply;
    if (one_rpc(endpoint, &connection, &reader, &hello, &reply, deadline) != 0 ||
        reply.type != GATE_HELLO_REPLY) {
        connection_close(&connection);
        return -1;
    }
    gate_message request = {.version = GATE_WIRE_VERSION,
                            .type = GATE_SCAN,
                            .request_id = 2,
                            .length = (uint16_t)length};
    memcpy(request.payload, payload, (size_t)length);
    int result = one_rpc(endpoint, &connection, &reader, &request, &reply, deadline);
    connection_close(&connection);
    if (result != 0 || reply.type != GATE_SCAN_REPLY)
        return -1;
    if (reply.length == 6 && memcmp(reply.payload, "ACCEPT", 6) == 0)
        return 1;
    if (reply.length == 6 && memcmp(reply.payload, "REJECT", 6) == 0)
        return 0;
    return -1;
}

int hub_link_check(hub_endpoint *endpoint, const char *gate_id) {
    static int legacy_hub_logged;
    size_t length = strlen(gate_id);
    if (!length || length > 63)
        return 0;
    long long deadline = now_ms() + HUB_SCAN_DEADLINE_MS;
    hub_connection connection;
    if (connection_open(endpoint, &connection, deadline) != 0)
        return 0;
    gate_frame_reader reader = {0};
    gate_message hello = {.version = GATE_WIRE_VERSION,
                          .type = GATE_HELLO,
                          .request_id = 1,
                          .length = (uint16_t)length};
    memcpy(hello.payload, gate_id, length);
    gate_message reply;
    int okay = one_rpc(endpoint, &connection, &reader, &hello, &reply, deadline) == 0 &&
               reply.type == GATE_HELLO_REPLY;
    if (okay) {
        gate_message config = {.version = GATE_WIRE_VERSION, .type = GATE_CONFIG, .request_id = 2};
        char hex[65];
        unsigned age = 0;
        int state = gate_ticket_list_status(hex, &age);
        int payload_length;
        if (state == 2)
            payload_length = snprintf((char *)config.payload, sizeof config.payload,
                                      "list=%s confirmed_age=%u", hex, age);
        else if (state == 1)
            payload_length =
                snprintf((char *)config.payload, sizeof config.payload, "list=%s", hex);
        else
            payload_length = snprintf((char *)config.payload, sizeof config.payload, "list=none");
        if (payload_length < 0 || (size_t)payload_length >= sizeof config.payload) {
            connection_close(&connection);
            return 0;
        }
        config.length = (uint16_t)payload_length;
        okay = one_rpc(endpoint, &connection, &reader, &config, &reply, deadline) == 0;
        if (okay && reply.type == GATE_ERROR) {
            if (!legacy_hub_logged) {
                gate_log("WARN", "hub_config", "state=legacy_hub");
                legacy_hub_logged = 1;
            }
            config.request_id = 3;
            config.length = 0;
            okay = one_rpc(endpoint, &connection, &reader, &config, &reply, deadline) == 0;
        }
        okay = okay && reply.type == GATE_CONFIG_REPLY && reply.length >= 6 &&
               memcmp(reply.payload, "scans=", 6) == 0;
    }
    connection_close(&connection);
    return okay;
}

int hub_report(hub_endpoint *endpoint, const char *scan_id, const char *gate_id,
               const char *barcode, const char *mac) {
    if (!barcode || !*barcode || strlen(barcode) > GATE_BARCODE_MAX)
        return -1;
    char payload[GATE_WIRE_MAX];
    int length = snprintf(payload, sizeof payload, "%s %s %s%s%s", scan_id, gate_id, barcode,
                          mac ? " " : "", mac ? mac : "");
    if (length <= 0 || (size_t)length >= sizeof payload)
        return -1;
    long long deadline = now_ms() + HUB_SCAN_DEADLINE_MS;
    hub_connection connection;
    if (connection_open(endpoint, &connection, deadline) != 0)
        return -1;
    gate_frame_reader reader = {0};
    if (connection.tls) {
        size_t gate_length = strlen(endpoint->gate_id);
        gate_message hello = {.version = GATE_WIRE_VERSION,
                              .type = GATE_HELLO,
                              .request_id = 0,
                              .length = (uint16_t)gate_length};
        memcpy(hello.payload, endpoint->gate_id, gate_length);
        gate_message reply;
        if (one_rpc(endpoint, &connection, &reader, &hello, &reply, deadline) != 0 ||
            reply.type != GATE_HELLO_REPLY) {
            connection_close(&connection);
            return -1;
        }
    }
    gate_message request = {.version = GATE_WIRE_VERSION,
                            .type = GATE_REPORT,
                            .request_id = 1,
                            .length = (uint16_t)length};
    memcpy(request.payload, payload, (size_t)length);
    gate_message reply;
    int result = one_rpc(endpoint, &connection, &reader, &request, &reply, deadline);
    connection_close(&connection);
    if (result == 0 && reply.type == GATE_ERROR)
        return HUB_REPORT_REFUSED;
    return result == 0 && reply.type == GATE_REPORT_REPLY && reply.length == 8 &&
                   memcmp(reply.payload, "RECORDED", 8) == 0
               ? 0
               : -1;
}
