#define _POSIX_C_SOURCE 200809L
#include "metrics.h"

int metrics_init(hub_metrics *metrics) {
    metrics->scans = metrics->tickets = 0;
    if (pthread_mutex_init(&metrics->store_lock, NULL))
        return -1;
    if (pthread_mutex_init(&metrics->stats_lock, NULL)) {
        (void)pthread_mutex_destroy(&metrics->store_lock);
        return -1;
    }
    return 0;
}
int metrics_record(hub_metrics *metrics, pthread_barrier_t *pause) {
    if (pthread_mutex_lock(&metrics->store_lock) != 0)
        return -1;
    if (pause) {
        int barrier = pthread_barrier_wait(pause);
        if (barrier != 0 && barrier != PTHREAD_BARRIER_SERIAL_THREAD)
            goto error_store;
    }
    if (pthread_mutex_lock(&metrics->stats_lock) != 0)
        goto error_store;
    ++metrics->scans;
    int stats = pthread_mutex_unlock(&metrics->stats_lock);
    int store = pthread_mutex_unlock(&metrics->store_lock);
    return stats == 0 && store == 0 ? 0 : -1;
error_store:
    (void)pthread_mutex_unlock(&metrics->store_lock);
    return -1;
}
int metrics_snapshot(hub_metrics *metrics, pthread_barrier_t *pause, unsigned *scans,
                     unsigned *tickets) {
    if (pthread_mutex_lock(&metrics->store_lock) != 0)
        return -1;
    if (pause) {
        int barrier = pthread_barrier_wait(pause);
        if (barrier != 0 && barrier != PTHREAD_BARRIER_SERIAL_THREAD)
            goto error_store;
    }
    if (pthread_mutex_lock(&metrics->stats_lock) != 0)
        goto error_store;
    *scans = metrics->scans;
    *tickets = metrics->tickets;
    int stats = pthread_mutex_unlock(&metrics->stats_lock);
    int store = pthread_mutex_unlock(&metrics->store_lock);
    return stats == 0 && store == 0 ? 0 : -1;
error_store:
    (void)pthread_mutex_unlock(&metrics->store_lock);
    return -1;
}
