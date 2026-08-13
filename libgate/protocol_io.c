#define _POSIX_C_SOURCE 200809L
#include "protocol_io.h"
#include <errno.h>
#include <poll.h>
#include <sys/socket.h>
#include <time.h>

static long long now_ms(void) {
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time) != 0)
        return -1;
    return (long long)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}
static int ready(int fd, short events, long long deadline) {
    for (;;) {
        long long remaining = deadline - now_ms();
        if (remaining <= 0) {
            errno = ETIMEDOUT;
            return -1;
        }
        struct pollfd p = {.fd = fd, .events = events};
        int result = poll(&p, 1, (int)remaining);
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
int gate_send_message(int fd, const gate_message *message, int timeout_ms) {
    unsigned char wire[GATE_WIRE_HEADER + GATE_WIRE_MAX];
    size_t length = 0, sent = 0;
    if (timeout_ms <= 0 || gate_frame_encode(message, wire, sizeof wire, &length) != 0) {
        errno = EINVAL;
        return -1;
    }
    long long deadline = now_ms() + timeout_ms;
    while (sent < length) {
        if (ready(fd, POLLOUT, deadline) != 0)
            return -1;
#ifdef MSG_NOSIGNAL
        ssize_t n = send(fd, wire + sent, length - sent, MSG_DONTWAIT | MSG_NOSIGNAL);
#else
        ssize_t n = send(fd, wire + sent, length - sent, MSG_DONTWAIT);
#endif
        if (n > 0)
            sent += (size_t)n;
        else if (n < 0 && (errno == EINTR || errno == EAGAIN))
            continue;
        else
            return -1;
    }
    return 0;
}
int gate_recv_message(int fd, gate_frame_reader *reader, gate_message *message, int timeout_ms) {
    if (timeout_ms <= 0) {
        errno = EINVAL;
        return -1;
    }
    long long deadline = now_ms() + timeout_ms;
    for (;;) {
        if (ready(fd, POLLIN, deadline) != 0)
            return -1;
        unsigned char byte;
        ssize_t n = recv(fd, &byte, 1, MSG_DONTWAIT);
        if (n == 0) {
            errno = ECONNRESET;
            return -1;
        }
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN)
                continue;
            return -1;
        }
        size_t consumed;
        int result = gate_frame_feed(reader, &byte, 1, &consumed, message);
        if (result == 1)
            return 0;
        if (result < 0) {
            errno = EPROTO;
            return -1;
        }
    }
}
int gate_rpc(int fd, gate_frame_reader *reader, const gate_message *request, gate_message *response,
             int timeout_ms, unsigned retries) {
    for (unsigned attempt = 0; attempt <= retries; ++attempt) {
        if (gate_send_message(fd, request, timeout_ms) != 0)
            return -1;
        if (gate_recv_message(fd, reader, response, timeout_ms) == 0) {
            if (response->request_id == request->request_id)
                return 0;
            errno = EPROTO;
            return -1;
        }
        if (errno != ETIMEDOUT)
            return -1;
    }
    errno = ETIMEDOUT;
    return -1;
}
