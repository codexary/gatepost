#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "arp_watch.h"
#include "log.h"
#include <arpa/inet.h>
#include <errno.h>
#include <net/ethernet.h>
#include <net/if_arp.h>
#include <netpacket/packet.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

bool arp_watch_conflict(const unsigned char *payload, size_t length,
                        const unsigned char own_ip[ARP_IPV4_SIZE],
                        const unsigned char own_mac[ARP_MAC_SIZE],
                        unsigned char other_mac[ARP_MAC_SIZE]) {
    if (length < ARP_PAYLOAD_SIZE || payload[0] != 0 || payload[1] != 1 || payload[2] != 8 ||
        payload[3] != 0 || payload[4] != ARP_MAC_SIZE || payload[5] != ARP_IPV4_SIZE ||
        payload[6] != 0 || (payload[7] != 1 && payload[7] != 2))
        return false;
    if (memcmp(payload + 14, own_ip, ARP_IPV4_SIZE) != 0 ||
        memcmp(payload + 8, own_mac, ARP_MAC_SIZE) == 0)
        return false;
    memcpy(other_mac, payload + 8, ARP_MAC_SIZE);
    return true;
}

bool arp_watch_report(arp_watch_limit *limit, const unsigned char mac[ARP_MAC_SIZE], time_t now) {
    if (limit->reported && memcmp(limit->mac, mac, ARP_MAC_SIZE) == 0 &&
        difftime(now, limit->last_report) < ARP_REPORT_SECONDS)
        return false;
    limit->reported = true;
    memcpy(limit->mac, mac, ARP_MAC_SIZE);
    limit->last_report = now;
    return true;
}

static int close_keeping_errno(int fd) {
    int error = errno;
    close(fd);
    errno = error;
    return -1;
}

int arp_watch_open(arp_watch *watch, const char *interface) {
    *watch = (arp_watch){.fd = -1};
    size_t length = strlen(interface);
    if (length == 0 || length >= sizeof watch->interface) {
        errno = EINVAL;
        return -1;
    }
    memcpy(watch->interface, interface, length + 1);
    int fd = socket(AF_PACKET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, htons(ETH_P_ARP));
    if (fd < 0)
        return -1;
    struct ifreq request = {0};
    memcpy(request.ifr_name, watch->interface, sizeof request.ifr_name);
    if (ioctl(fd, SIOCGIFINDEX, &request) != 0)
        return close_keeping_errno(fd);
    struct sockaddr_ll address = {.sll_family = AF_PACKET,
                                  .sll_protocol = htons(ETH_P_ARP),
                                  .sll_ifindex = request.ifr_ifindex};
    if (bind(fd, (const struct sockaddr *)&address, sizeof address) != 0 ||
        ioctl(fd, SIOCGIFHWADDR, &request) != 0)
        return close_keeping_errno(fd);
    if (request.ifr_hwaddr.sa_family != ARPHRD_ETHER) {
        errno = EAFNOSUPPORT;
        return close_keeping_errno(fd);
    }
    memcpy(watch->mac, request.ifr_hwaddr.sa_data, ARP_MAC_SIZE);
    watch->fd = fd;
    return 0;
}

void arp_watch_read(arp_watch *watch) {
    if (watch->fd < 0)
        return;
    for (;;) {
        unsigned char payload[ARP_PAYLOAD_SIZE];
        struct sockaddr_ll sender = {0};
        socklen_t sender_length = sizeof sender;
        ssize_t length = recvfrom(watch->fd, payload, sizeof payload, 0, (struct sockaddr *)&sender,
                                  &sender_length);
        if (length < 0) {
            if (errno == EINTR)
                continue;
            if (errno != EAGAIN && errno != EWOULDBLOCK)
                arp_watch_close(watch);
            return;
        }
        if (sender.sll_pkttype == PACKET_OUTGOING)
            continue;
        struct ifreq request = {0};
        memcpy(request.ifr_name, watch->interface, sizeof request.ifr_name);
        if (ioctl(watch->fd, SIOCGIFADDR, &request) != 0 || request.ifr_addr.sa_family != AF_INET)
            continue;
        struct sockaddr_in address;
        memcpy(&address, &request.ifr_addr, sizeof address);
        unsigned char other_mac[ARP_MAC_SIZE];
        if (!arp_watch_conflict(payload, (size_t)length, (const unsigned char *)&address.sin_addr,
                                watch->mac, other_mac))
            continue;
        char ip[INET_ADDRSTRLEN];
        struct timespec now;
        if (!inet_ntop(AF_INET, &address.sin_addr, ip, sizeof ip) ||
            clock_gettime(CLOCK_MONOTONIC, &now) != 0 ||
            !arp_watch_report(&watch->limit, other_mac, now.tv_sec))
            continue;
        gate_log("WARN", "address_conflict", "ip=%s mac=%02x:%02x:%02x:%02x:%02x:%02x interface=%s",
                 ip, (unsigned)other_mac[0], (unsigned)other_mac[1], (unsigned)other_mac[2],
                 (unsigned)other_mac[3], (unsigned)other_mac[4], (unsigned)other_mac[5],
                 watch->interface);
    }
}

void arp_watch_close(arp_watch *watch) {
    if (watch->fd >= 0)
        close(watch->fd);
    watch->fd = -1;
}
