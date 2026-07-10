#ifndef GATEPOST_DC_DNS_H
#define GATEPOST_DC_DNS_H

#include <stdbool.h>
#include <time.h>

enum { DC_TTL_SECONDS = 5, STALE_LIMIT_SECONDS = 30 };

typedef enum { DNS_UNKNOWN, DNS_RESOLVED, DNS_STALE, DNS_FAILED } dc_dns_state;

typedef enum {
    DC_DNS_NONE,
    DC_DNS_RESOLVED,
    DC_DNS_RECOVERED,
    DC_DNS_STALE,
    DC_DNS_NEVER_RESOLVED,
    DC_DNS_STALE_EXPIRED
} dc_dns_event;

typedef struct {
    dc_dns_state state;
    bool ever_resolved;
    time_t last_good; // monotonic seconds of the last successful lookup
} dc_dns;

// Applies one lookup result at monotonic time now and returns the transition to log, if any.
// After a failure the cached addresses stay usable while the state is DNS_STALE.
static inline dc_dns_event dc_dns_update(dc_dns *dns, time_t now, bool resolved) {
    if (resolved) {
        dc_dns_event event = dns->state == DNS_RESOLVED ? DC_DNS_NONE
                             : dns->ever_resolved       ? DC_DNS_RECOVERED
                                                        : DC_DNS_RESOLVED;
        dns->state = DNS_RESOLVED;
        dns->ever_resolved = true;
        dns->last_good = now;
        return event;
    }
    dc_dns_state next =
        dns->ever_resolved && now - dns->last_good <= STALE_LIMIT_SECONDS ? DNS_STALE : DNS_FAILED;
    if (next == dns->state)
        return DC_DNS_NONE;
    dns->state = next;
    if (next == DNS_STALE)
        return DC_DNS_STALE;
    return dns->ever_resolved ? DC_DNS_STALE_EXPIRED : DC_DNS_NEVER_RESOLVED;
}

#endif
