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
    gate_store *tickets;
    admission *admissions;
    int initialized;
} report_store;
/* Authenticate the full report identity before recording or de-duplicating it. */
int reports_verify_mac(const char *directory, const char *id, const char *gate_id,
                       const char *barcode, const char *hex);
int reports_init(report_store *reports, const char *path, gate_store *tickets,
                 admission *admissions);
/* 1 new, 0 already recorded, -1 storage failure, -2 ID collision. */
int reports_record(report_store *reports, const char *id, const char *gate_id, const char *barcode);
unsigned reports_duplicate_count(report_store *reports);
void reports_free(report_store *reports);
#endif
