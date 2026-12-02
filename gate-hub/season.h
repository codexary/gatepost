#ifndef GATE_HUB_SEASON_H
#define GATE_HUB_SEASON_H
#include <openssl/ssl.h>
#include <stddef.h>
#include <time.h>

typedef struct season_snapshot {
    unsigned char *bytes;
    size_t length;
    char etag[67];
    time_t installed_at;
    size_t references;
} season_snapshot;

season_snapshot *season_snapshot_new(unsigned char *bytes, size_t length);
season_snapshot *season_snapshot_acquire(void);
void season_snapshot_release(season_snapshot *snapshot);
season_snapshot *season_snapshot_swap(season_snapshot *snapshot);
int status_start(SSL_CTX *context, const char *tls_server_name);
void status_set_duplicates(unsigned count);
#endif
