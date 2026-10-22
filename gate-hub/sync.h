#ifndef GATE_SYNC_H
#define GATE_SYNC_H
int hub_sync_tls_files_set(void);
const char *hub_dc_host(void);
int hub_sync_once(const char *url, const char *output, const char *connect_to);
int hub_sync_start(void);
#endif
