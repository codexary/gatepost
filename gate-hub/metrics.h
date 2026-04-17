#ifndef GATE_HUB_METRICS_H
#define GATE_HUB_METRICS_H
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
typedef struct {
    pthread_mutex_t store_lock;
    pthread_mutex_t stats_lock;
    unsigned scans;
    unsigned tickets;
    atomic_uint record_failures;
    atomic_bool fail_next_record;
} hub_metrics;
int metrics_init(hub_metrics *metrics);
int metrics_record(hub_metrics *metrics, pthread_barrier_t *pause);
int metrics_snapshot(hub_metrics *metrics, pthread_barrier_t *pause, unsigned *scans,
                     unsigned *tickets);
#endif
