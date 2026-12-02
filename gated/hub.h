#ifndef GATEPOST_HUB_H
#define GATEPOST_HUB_H

#include "security.h"
#include <openssl/ssl.h>
#include <stdint.h>
#include <sys/socket.h>
#include <sys/types.h>

enum { HUB_SCAN_DEADLINE_MS = 300, HUB_RESOLVE_DEADLINE_MS = 300, HUB_ADDR_MAX = 4 };
typedef struct {
    char host[128];
    const char *server_name;
    char gate_id[64];
    int mac_enabled;
    unsigned char mac_key[crypto_auth_hmacsha256_KEYBYTES];
    const char *last_reason;
    int link_state;
    const char *logged_reason;
    SSL_CTX *tls_context;
    uint16_t port;
    struct sockaddr_storage addresses[HUB_ADDR_MAX];
    socklen_t lengths[HUB_ADDR_MAX];
    int count;
    int resolver_fd;
    pid_t resolver_pid;
} hub_endpoint;

int hub_parse(const char *text, hub_endpoint *endpoint);
int hub_start(hub_endpoint *endpoint);
void hub_stop(hub_endpoint *endpoint);
void hub_log_link(hub_endpoint *endpoint, int connected);
/* 1 ACCEPT, 0 REJECT, -1 unavailable or invalid response. */
int hub_scan(hub_endpoint *endpoint, const char *barcode);
int hub_link_check(hub_endpoint *endpoint, const char *gate_id);
enum { HUB_REPORT_REFUSED = -2 };
/* 0 recorded, HUB_REPORT_REFUSED on GATE_ERROR, -1 on no usable reply or bad input. */
int hub_report(hub_endpoint *endpoint, const char *scan_id, const char *gate_id,
               const char *barcode, const char *mac);

#endif
