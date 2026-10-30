#ifndef GATE_SYNC_H
#define GATE_SYNC_H
#include <curl/curl.h>
typedef struct {
    CURLcode curl_result;
    long http_status;
    const char *local_reason;
} hub_sync_failure;
int hub_sync_tls_files_set(void);
const char *hub_dc_host(void);
int hub_sync_once(const char *url, const char *output, const char *connect_to,
                  hub_sync_failure *failure);
typedef int (*hub_sync_install)(int download_ok, const char *output, void *context);
int hub_sync_start(hub_sync_install install, void *context);
#endif
