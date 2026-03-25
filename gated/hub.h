#ifndef GATEPOST_HUB_H
#define GATEPOST_HUB_H

#include <stdint.h>

enum { HUB_SCAN_DEADLINE_MS = 300 };
typedef struct {
    char host[128];
    uint16_t port;
} hub_endpoint;

int hub_parse(const char *text, hub_endpoint *endpoint);
/* 1 ACCEPT, 0 REJECT, -1 unavailable or invalid response. */
int hub_scan(const hub_endpoint *endpoint, const char *barcode);

#endif
