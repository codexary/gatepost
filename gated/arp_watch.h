#ifndef GATEPOST_ARP_WATCH_H
#define GATEPOST_ARP_WATCH_H

#include <net/if.h>
#include <stdbool.h>
#include <stddef.h>
#include <time.h>

enum { ARP_MAC_SIZE = 6, ARP_IPV4_SIZE = 4, ARP_PAYLOAD_SIZE = 28, ARP_REPORT_SECONDS = 10 };

typedef struct {
    bool reported;
    unsigned char mac[ARP_MAC_SIZE];
    time_t last_report;
} arp_watch_limit;

typedef struct {
    int fd;
    char interface[IF_NAMESIZE];
    unsigned char mac[ARP_MAC_SIZE];
    arp_watch_limit limit;
} arp_watch;

/* IPv4 addresses are four bytes in network order. */
bool arp_watch_conflict(const unsigned char *payload, size_t length,
                        const unsigned char own_ip[ARP_IPV4_SIZE],
                        const unsigned char own_mac[ARP_MAC_SIZE],
                        unsigned char other_mac[ARP_MAC_SIZE]);
bool arp_watch_report(arp_watch_limit *limit, const unsigned char mac[ARP_MAC_SIZE], time_t now);
int arp_watch_open(arp_watch *watch, const char *interface);
void arp_watch_read(arp_watch *watch);
void arp_watch_close(arp_watch *watch);

#endif
