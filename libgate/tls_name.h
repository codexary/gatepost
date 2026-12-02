#ifndef GATE_TLS_NAME_H
#define GATE_TLS_NAME_H

#define HUB_SERVICE_NAME_DEFAULT "hub.venue.lan"

/* Return the default when unset, or NULL for an invalid DNS host name. */
const char *gate_tls_server_name(const char *configured);

#endif
