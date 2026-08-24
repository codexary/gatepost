#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

enum { PORT = 7001, DISCOVERY = 7002, LIMIT = 32 };
static long long milliseconds(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) {
        perror("clock_gettime");
        exit(1);
    }
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static int bind_udp(int port) {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        perror("socket");
        exit(1);
    }
    int reuse = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) != 0) {
        perror("reuse");
        exit(1);
    }
    struct sockaddr_in a = {
        .sin_family = AF_INET, .sin_port = htons((uint16_t)port), .sin_addr.s_addr = INADDR_ANY};
    if (bind(fd, (struct sockaddr *)&a, sizeof a) != 0) {
        perror("bind");
        exit(1);
    }
    return fd;
}
static void server(void) {
    int fd = bind_udp(PORT), discover = bind_udp(DISCOVERY);
    uint32_t next = 1, pending[LIMIT] = {0};
    uint32_t active_address = 0;
    uint16_t active_port = 0;
    printf("udp server port=%d discovery=%d\n", PORT, DISCOVERY);
    fflush(stdout);
    for (;;) {
        struct pollfd p[2] = {{.fd = fd, .events = POLLIN}, {.fd = discover, .events = POLLIN}};
        if (poll(p, 2, -1) < 0) {
            if (errno == EINTR)
                continue;
            perror("poll");
            exit(1);
        }
        if (p[1].revents & POLLIN) {
            char request[32];
            struct sockaddr_in source;
            socklen_t length = sizeof source;
            ssize_t n =
                recvfrom(discover, request, sizeof request, 0, (struct sockaddr *)&source, &length);
            if (n == 8 && memcmp(request, "DISCOVER", 8) == 0) {
                const char *reply = "10.77.10.10";
                if (sendto(discover, reply, strlen(reply), 0, (struct sockaddr *)&source, length) <
                    0)
                    perror("discovery reply");
            }
        }
        if (p[0].revents & POLLIN) {
            unsigned char packet[8];
            struct sockaddr_in source;
            socklen_t length = sizeof source;
            ssize_t n = recvfrom(fd, packet, sizeof packet, 0, (struct sockaddr *)&source, &length);
            if (n != 8 || memcmp(packet, "SCAN", 4) != 0)
                continue;
            if (source.sin_addr.s_addr != active_address || source.sin_port != active_port) {
                active_address = source.sin_addr.s_addr;
                active_port = source.sin_port;
                next = 1;
                memset(pending, 0, sizeof pending);
            }
            uint32_t network_seq;
            memcpy(&network_seq, packet + 4, 4);
            uint32_t seq = ntohl(network_seq);
            if (seq >= next && seq < next + LIMIT)
                pending[seq % LIMIT] = seq;
            while (pending[next % LIMIT] == next) {
                pending[next % LIMIT] = 0;
                ++next;
            }
            unsigned char ack[8] = {'A', 'C', 'K', '!'};
            uint32_t network_ack = htonl(next - 1);
            memcpy(ack + 4, &network_ack, 4);
            if (sendto(fd, ack, sizeof ack, 0, (struct sockaddr *)&source, length) < 0)
                perror("ack");
        }
    }
}
static void client(const char *host, unsigned count, unsigned window) {
    if (window == 0 || window > LIMIT || count == 0)
        exit(2);
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        perror("socket");
        exit(1);
    }
    struct sockaddr_in target = {.sin_family = AF_INET, .sin_port = htons(PORT)};
    if (inet_pton(AF_INET, host, &target.sin_addr) != 1)
        exit(2);
    if (connect(fd, (struct sockaddr *)&target, sizeof target) != 0) {
        perror("connect");
        exit(1);
    }
    uint32_t base = 1, next = 1, retransmits = 0;
    long long began = milliseconds(), last_send = began;
    while (base <= count) {
        while (next <= count && next < base + window) {
            unsigned char packet[8] = {'S', 'C', 'A', 'N'};
            uint32_t seq = htonl(next++);
            memcpy(packet + 4, &seq, 4);
            if (send(fd, packet, sizeof packet, 0) != sizeof packet) {
                perror("send");
                exit(1);
            }
            last_send = milliseconds();
        }
        struct pollfd p = {.fd = fd, .events = POLLIN};
        int wait = (int)(last_send + 200 - milliseconds());
        if (wait < 0)
            wait = 0;
        int ready = poll(&p, 1, wait);
        if (ready < 0 && errno != EINTR) {
            perror("poll");
            exit(1);
        }
        if (ready > 0 && (p.revents & POLLIN)) {
            unsigned char ack[8];
            ssize_t n = recv(fd, ack, sizeof ack, 0);
            if (n == 8 && memcmp(ack, "ACK!", 4) == 0) {
                uint32_t value;
                memcpy(&value, ack + 4, 4);
                value = ntohl(value);
                if (value >= base && value <= count)
                    base = value + 1;
            }
        }
        if (base < next && milliseconds() - last_send >= 200) {
            for (uint32_t seq = base; seq < next; ++seq) {
                unsigned char packet[8] = {'S', 'C', 'A', 'N'};
                uint32_t number = htonl(seq);
                memcpy(packet + 4, &number, 4);
                if (send(fd, packet, sizeof packet, 0) != sizeof packet) {
                    perror("retransmit");
                    exit(1);
                }
                ++retransmits;
            }
            last_send = milliseconds();
        }
        if (milliseconds() - began > 60000) {
            fprintf(stderr, "timeout delivered=%u\n", base - 1);
            exit(1);
        }
    }
    long long elapsed = milliseconds() - began;
    printf("window=%u delivered=%u retransmissions=%u elapsed_ms=%lld reports_per_sec=%.2f\n",
           window, count, retransmits, elapsed, count * 1000.0 / (double)(elapsed ? elapsed : 1));
    if (close(fd) != 0)
        perror("close");
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "server")) {
        server();
        return 0;
    }
    if (argc == 5 && !strcmp(argv[1], "client")) {
        char *end;
        unsigned long count = strtoul(argv[3], &end, 10);
        if (*end || count > 1000000)
            return 2;
        unsigned long window = strtoul(argv[4], &end, 10);
        if (*end || window > LIMIT)
            return 2;
        client(argv[2], (unsigned)count, (unsigned)window);
        return 0;
    }
    fprintf(stderr, "usage: udp_scan server | client ADDRESS COUNT WINDOW\n");
    return 2;
}
