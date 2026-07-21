#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "hub.h"
#include "log.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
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
        resolve_loop(endpoint, channel[1]);
        _exit(0);
    }
    close(channel[1]);
    endpoint->resolver_fd = channel[0];
    endpoint->resolver_pid = child;
    return 0;
}

void hub_stop(hub_endpoint *endpoint) {
    if (endpoint->resolver_fd >= 0)
        (void)close(endpoint->resolver_fd);
    if (endpoint->resolver_pid > 0) {
        (void)kill(endpoint->resolver_pid, SIGTERM);
        int status;
        while (waitpid(endpoint->resolver_pid, &status, 0) < 0 && errno == EINTR) {
        }
    }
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
    if (connected == 0)
        return fd;
    close(fd);
    return -1;
}

static int hub_exchange(hub_endpoint *endpoint, const char *request, char *response,
                        size_t capacity) {
    long long deadline = now_ms() + HUB_SCAN_DEADLINE_MS;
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
    if (fd < 0) {
        endpoint->last_reason = endpoint->count == 0    ? "resolver"
                                : errno == ECONNREFUSED ? "refused"
                                                        : "timeout";
        return -1;
    }
    endpoint->last_reason = "timeout";
    size_t request_length = strlen(request);
    size_t offset = 0;
    while (offset < request_length) {
        if (wait_fd(fd, POLLOUT, deadline) != 0) {
            close(fd);
            return -1;
        }
        ssize_t written = send(fd, request + offset, request_length - offset, MSG_NOSIGNAL);
        if (written < 0 && (errno == EAGAIN || errno == EINTR))
            continue;
        if (written <= 0) {
            close(fd);
            return -1;
        }
        offset += (size_t)written;
    }
    size_t used = 0;
    while (used + 1 < capacity) {
        if (wait_fd(fd, POLLIN, deadline) != 0) {
            close(fd);
            return -1;
        }
        ssize_t received = recv(fd, response + used, 1, 0);
        if (received < 0 && (errno == EAGAIN || errno == EINTR))
            continue;
        if (received <= 0) {
            close(fd);
            return -1;
        }
        if (response[used++] == '\n')
            break;
    }
    close(fd);
    response[used] = '\0';
    return used && response[used - 1] == '\n' ? 0 : -1;
}

int hub_scan(hub_endpoint *endpoint, const char *barcode) {
    char request[128], response[16];
    int length = snprintf(request, sizeof request, "SCAN %s %s\n", endpoint->gate_id, barcode);
    if (length < 0 || (size_t)length >= sizeof request ||
        hub_exchange(endpoint, request, response, sizeof response) != 0)
        return -1;
    if (strcmp(response, "ACCEPT\n") == 0)
        return 1;
    if (strcmp(response, "REJECT\n") == 0)
        return 0;
    return -1;
}

int hub_link_check(hub_endpoint *endpoint, const char *gate_id) {
    char request[64], response[64];
    int length = snprintf(request, sizeof request, "STATS %s\n", gate_id);
    if (length < 0 || (size_t)length >= sizeof request)
        return 0;
    return hub_exchange(endpoint, request, response, sizeof response) == 0 &&
           strncmp(response, "scans=", 6) == 0 && strstr(response, " tickets=") != NULL;
}
