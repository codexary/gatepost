#ifndef GATE_HUB_PROMETHEUS_H
#define GATE_HUB_PROMETHEUS_H
#include <stddef.h>

void prometheus_scan(const char *gate, const char *result, double seconds);
void prometheus_connection(const char *gate, int delta);
void prometheus_stats(const char *gate);
/* hex is NULL for an empty or invalid report, "none" for no installed list.
   Returns 1 only when an invalid report needs its once-per-gate warning. */
int prometheus_gate_list(const char *gate, const char *hex, int has_age, unsigned age, int valid);
void prometheus_queue(size_t depth);
void prometheus_sync(int success);
void prometheus_http(const char *route, int status);
void prometheus_http_tickets_incomplete(void);
void prometheus_tls_failure(int status_listener, const char *reason);
void prometheus_status_queue_full(void);
int prometheus_render(const char *version, double list_age_seconds, char **body, size_t *length);
#endif
