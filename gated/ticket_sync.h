#ifndef GATED_TICKET_SYNC_H
#define GATED_TICKET_SYNC_H
#include "tls.h"

typedef struct {
    const gated_tls_files *files;
    const char *connect_to;
} gate_ticket_tls;

int gate_fetch_tickets(const char *url, const char *path, const gate_ticket_tls *tls);
/* Returns 0 for no verified list, 1 for an unconfirmed list, or 2 for a
   list confirmed since this process started. */
int gate_ticket_list_status(char hex[65], unsigned *confirmed_age);
#endif
