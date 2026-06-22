#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static int send_full(int fd, const char *data, size_t length) {
    while (length) {
        ssize_t n = send(fd, data, length, 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        data += n;
        length -= (size_t)n;
    }
    return 0;
}
static int recv_line(int fd, char *out, size_t cap) {
    size_t used = 0;
    while (used + 1 < cap) {
        ssize_t n = recv(fd, out + used, 1, 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        if (out[used++] == '\n') {
            out[used] = 0;
            return 0;
        }
    }
    return -1;
}
static int connect_hub(const char *host, const char *port) {
    struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    struct addrinfo *addresses = NULL;
    int result = getaddrinfo(host, port, &hints, &addresses);
    if (result != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(result));
        return -1;
    }
    int fd = -1;
    for (struct addrinfo *p = addresses; p; p = p->ai_next) {
        fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (fd < 0)
            continue;
        if (connect(fd, p->ai_addr, p->ai_addrlen) == 0)
            break;
        if (close(fd) != 0)
            perror("close");
        fd = -1;
    }
    freeaddrinfo(addresses);
    return fd;
}
int gated_network(const char *host, const char *port, const char *interval_text) {
    char *end = NULL;
    long interval = strtol(interval_text, &end, 10);
    if (!end || *end || interval < 1 || interval > 3600)
        return 2;
    for (;;) {
        int fd = connect_hub(host, port);
        if (fd >= 0) {
            char line[128];
            if (send_full(fd, "STATS\n", 6) == 0 && recv_line(fd, line, sizeof line) == 0)
                printf("hub=%s:%s %s", host, port, line);
            else
                perror("hub exchange");
            const char *hold = getenv("GATEPOST_HOLD_SECS");
            if (hold)
                sleep((unsigned)atoi(hold));
            if (close(fd) != 0)
                perror("close");
            if (fflush(stdout) != 0)
                return 1;
        } else
            perror("connect hub");
        struct timespec pause = {.tv_sec = interval};
        while (nanosleep(&pause, &pause) != 0 && errno == EINTR) {
        }
    }
}
