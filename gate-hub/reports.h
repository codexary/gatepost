#ifndef GATE_HUB_REPORTS_H
#define GATE_HUB_REPORTS_H
#include "admission.h"
#include "tickets.h"
#include <pthread.h>
#include <stddef.h>

typedef struct {
    char id[33];
    char gate_id[64];
    char barcode[GATE_BARCODE_MAX + 1];
} report_entry;
typedef struct {
    pthread_mutex_t lock;
    report_entry *entries;
    size_t count, capacity;
    unsigned duplicates;
    char path[512];
    int directory_synced;
    int initialized;
} report_store;
/* Shared request outcomes: callers emit diagnostics, never the verifiers. */
typedef enum {
    HUB_REQUEST_OK,
    HUB_MAC_MISSING,
    HUB_UNKNOWN_GATE,
    HUB_MAC_INVALID,
    HUB_INVALID_BARCODE,
    HUB_INVALID_REPORT,
    HUB_REPORT_CONFLICT,
    HUB_STORAGE_FAILED,
    HUB_MAC_REQUIRED,
    HUB_GATE_MISMATCH
} hub_refusal;
/* Authenticate the full report identity before recording or de-duplicating it.
   UNKNOWN_GATE includes an unreadable or malformed key file. */
hub_refusal reports_verify_mac(const char *directory, const char *id, const char *gate_id,
                               const char *barcode, const char *hex);
int reports_init(report_store *reports, const char *path, gate_store *tickets,
                 admission *admissions);
/* 1 new, 0 already recorded, -1 storage failure, -2 ID collision. */
/* The caller marks a newly reported ticket under the hub's store lock. */
int reports_record(report_store *reports, const char *id, const char *gate_id, const char *barcode);
/* Caller frees the copied barcode array. */
int reports_barcodes_copy(report_store *reports, char (**barcodes)[GATE_BARCODE_MAX + 1],
                          size_t *count);
unsigned reports_duplicate_count(report_store *reports);
void reports_free(report_store *reports);
#endif
