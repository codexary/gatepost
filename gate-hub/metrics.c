#define _POSIX_C_SOURCE 200809L
#include "metrics.h"

int metrics_init(hub_metrics *metrics) {
    metrics->scans = metrics->tickets = 0;
    if (pthread_mutex_init(&metrics->store_lock, NULL))
        return -1;
    if (pthread_mutex_init(&metrics->stats_lock, NULL))
        return -1;
    return 0;
}
void metrics_record(hub_metrics *metrics, pthread_barrier_t *pause) {
    (void)pthread_mutex_lock(&metrics->store_lock);
    if (pause)
        (void)pthread_barrier_wait(pause);
    (void)pthread_mutex_lock(&metrics->stats_lock);
    ++metrics->scans;
    (void)pthread_mutex_unlock(&metrics->stats_lock);
    (void)pthread_mutex_unlock(&metrics->store_lock);
}
void metrics_snapshot(hub_metrics *metrics, pthread_barrier_t *pause, unsigned *scans,
                      unsigned *tickets) {
    (void)pthread_mutex_lock(&metrics->stats_lock);
    if (pause)
        (void)pthread_barrier_wait(pause);
    (void)pthread_mutex_lock(&metrics->store_lock);
    *scans = metrics->scans;
    *tickets = metrics->tickets;
    (void)pthread_mutex_unlock(&metrics->store_lock);
    (void)pthread_mutex_unlock(&metrics->stats_lock);
}
