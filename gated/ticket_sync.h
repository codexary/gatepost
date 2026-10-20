#ifndef GATED_TICKET_SYNC_H
#define GATED_TICKET_SYNC_H
#include "tls.h"

typedef struct {
    const gated_tls_files *files;
    const char *connect_to;
} gate_ticket_tls;

int gate_fetch_tickets(const char *url, const char *path, const gate_ticket_tls *tls);
#endif
