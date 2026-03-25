#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "hub.h"
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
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

static int wait_fd(int fd, short events, long long deadline) {
    for (;;) {
        long long remaining = deadline - now_ms();
        if (remaining <= 0)
            return -1;
        struct pollfd item = {.fd = fd, .events = events};
        int ready = poll(&item, 1, (int)remaining);
        if (ready > 0)
            return 0;
        if (ready < 0 && errno == EINTR)
            continue;
        return -1;
    }
}

static int connect_one(const struct addrinfo *address, long long deadline) {
    int fd = socket(address->ai_family, address->ai_socktype | SOCK_NONBLOCK | SOCK_CLOEXEC,
                    address->ai_protocol);
    if (fd < 0)
        return -1;
    int connected = connect(fd, address->ai_addr, address->ai_addrlen);
    if (connected < 0 && errno == EINPROGRESS) {
        if (wait_fd(fd, POLLOUT, deadline) == 0) {
            int error = 0;
            socklen_t length = sizeof error;
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) == 0 && !error)
                connected = 0;
        }
    }
    if (connected == 0)
        return fd;
    close(fd);
    return -1;
}

int hub_scan(const hub_endpoint *endpoint, const char *barcode) {
    long long deadline = now_ms() + HUB_SCAN_DEADLINE_MS;
    char port[6];
    int length = snprintf(port, sizeof port, "%u", endpoint->port);
    if (length < 0 || (size_t)length >= sizeof port)
        return -1;
    struct addrinfo hints = {.ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM};
    struct addrinfo *addresses = NULL;
    if (getaddrinfo(endpoint->host, port, &hints, &addresses) != 0)
        return -1;
    int fd = -1;
    for (struct addrinfo *it = addresses; it && fd < 0; it = it->ai_next)
        fd = connect_one(it, deadline);
    freeaddrinfo(addresses);
    if (fd < 0)
        return -1;
    char request[128];
    length = snprintf(request, sizeof request, "SCAN %s\n", barcode);
    if (length < 0 || (size_t)length >= sizeof request) {
        close(fd);
        return -1;
    }
    size_t offset = 0;
    while (offset < (size_t)length) {
        if (wait_fd(fd, POLLOUT, deadline) != 0) {
            close(fd);
            return -1;
        }
        ssize_t written = send(fd, request + offset, (size_t)length - offset, MSG_NOSIGNAL);
        if (written < 0 && (errno == EAGAIN || errno == EINTR))
            continue;
        if (written <= 0) {
            close(fd);
            return -1;
        }
        offset += (size_t)written;
    }
    char response[16];
    size_t used = 0;
    while (used + 1 < sizeof response) {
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
    if (strcmp(response, "ACCEPT\n") == 0)
        return 1;
    if (strcmp(response, "REJECT\n") == 0)
        return 0;
    return -1;
}
