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

enum {
    PORT = 7001,
    DISCOVERY = 7002,
    LIMIT = 32,
    SESSIONS = 64,
    GATE_ID_SIZE = 16,
    PACKET_SIZE = 24
};
typedef struct {
    struct sockaddr_in peer;
    unsigned char gate_id[GATE_ID_SIZE];
    uint32_t next, pending[LIMIT];
    int active;
} session;
static ssize_t receive_datagram(int fd, unsigned char *buffer, size_t capacity,
                                struct sockaddr_in *peer, int *truncated) {
    struct iovec data = {.iov_base = buffer, .iov_len = capacity};
    struct msghdr message = {
        .msg_name = peer, .msg_namelen = sizeof *peer, .msg_iov = &data, .msg_iovlen = 1};
    ssize_t length = recvmsg(fd, &message, MSG_TRUNC);
    *truncated = (message.msg_flags & MSG_TRUNC) != 0 || length > (ssize_t)capacity;
    return length;
}
static session *find_session(session *entries, const struct sockaddr_in *peer,
                             const unsigned char *gate_id) {
    session *empty = NULL;
    for (size_t i = 0; i < SESSIONS; ++i) {
        session *item = &entries[i];
        if (!item->active) {
            if (!empty)
                empty = item;
            continue;
        }
        if (item->peer.sin_addr.s_addr == peer->sin_addr.s_addr &&
            item->peer.sin_port == peer->sin_port &&
            memcmp(item->gate_id, gate_id, GATE_ID_SIZE) == 0)
            return item;
    }
    if (empty) {
        *empty = (session){.peer = *peer, .next = 1, .active = 1};
        memcpy(empty->gate_id, gate_id, GATE_ID_SIZE);
    }
    return empty;
}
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
    session entries[SESSIONS] = {0};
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
            unsigned char request[256];
            struct sockaddr_in source;
            int truncated = 0;
            ssize_t n = receive_datagram(discover, request, sizeof request, &source, &truncated);
            if (!truncated && n == 8 && memcmp(request, "DISCOVER", 8) == 0) {
                const char *reply = "10.77.10.10";
                if (sendto(discover, reply, strlen(reply), 0, (struct sockaddr *)&source,
                           sizeof source) < 0)
                    perror("discovery reply");
            }
        }
        if (p[0].revents & POLLIN) {
            unsigned char packet[256];
            struct sockaddr_in source;
            int truncated = 0;
            ssize_t n = receive_datagram(fd, packet, sizeof packet, &source, &truncated);
            if (truncated || n != PACKET_SIZE || memcmp(packet, "SCAN", 4) != 0)
                continue;
            session *current = find_session(entries, &source, packet + 8);
            if (!current)
                continue;
            uint32_t network_seq;
            memcpy(&network_seq, packet + 4, 4);
            uint32_t seq = ntohl(network_seq);
            if (seq >= current->next && seq < current->next + LIMIT)
                current->pending[seq % LIMIT] = seq;
            while (current->pending[current->next % LIMIT] == current->next) {
                current->pending[current->next % LIMIT] = 0;
                ++current->next;
            }
            unsigned char ack[8] = {'A', 'C', 'K', '!'};
            uint32_t network_ack = htonl(current->next - 1);
            memcpy(ack + 4, &network_ack, 4);
            if (sendto(fd, ack, sizeof ack, 0, (struct sockaddr *)&source, sizeof source) < 0)
                perror("ack");
        }
    }
}
static void client(const char *host, unsigned count, unsigned window, const char *gate_id) {
    if (window == 0 || window > LIMIT || count == 0)
        exit(2);
    if (!gate_id || !*gate_id || strlen(gate_id) > GATE_ID_SIZE)
        exit(2);
    unsigned char identity[GATE_ID_SIZE] = {0};
    for (size_t i = 0; i < strlen(gate_id); ++i)
        identity[i] = (unsigned char)gate_id[i];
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
            unsigned char packet[PACKET_SIZE] = {'S', 'C', 'A', 'N'};
            uint32_t seq = htonl(next++);
            memcpy(packet + 4, &seq, 4);
            memcpy(packet + 8, identity, GATE_ID_SIZE);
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
            unsigned char ack[256];
            struct sockaddr_in source;
            int truncated = 0;
            ssize_t n = receive_datagram(fd, ack, sizeof ack, &source, &truncated);
            if (!truncated && n == 8 && memcmp(ack, "ACK!", 4) == 0) {
                uint32_t value;
                memcpy(&value, ack + 4, 4);
                value = ntohl(value);
                if (value >= base && value < next && value <= count)
                    base = value + 1;
            }
        }
        if (base < next && milliseconds() - last_send >= 200) {
            for (uint32_t seq = base; seq < next; ++seq) {
                unsigned char packet[PACKET_SIZE] = {'S', 'C', 'A', 'N'};
                uint32_t number = htonl(seq);
                memcpy(packet + 4, &number, 4);
                memcpy(packet + 8, identity, GATE_ID_SIZE);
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
    if ((argc == 5 || argc == 6) && !strcmp(argv[1], "client")) {
        char *end;
        unsigned long count = strtoul(argv[3], &end, 10);
        if (*end || count > 1000000)
            return 2;
        unsigned long window = strtoul(argv[4], &end, 10);
        if (*end || window > LIMIT)
            return 2;
        client(argv[2], (unsigned)count, (unsigned)window, argc == 6 ? argv[5] : "gate1");
        return 0;
    }
    fprintf(stderr, "usage: udp_scan server | client ADDRESS COUNT WINDOW [GATE_ID]\n");
    return 2;
}
