#define _POSIX_C_SOURCE 200809L
#include "metrics.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    hub_metrics *metrics;
    pthread_barrier_t *pause;
} task;
static void *record(void *arg) {
    task *work = arg;
    metrics_record(work->metrics, work->pause);
    return NULL;
}
static void *snapshot(void *arg) {
    task *work = arg;
    unsigned scans, tickets;
    metrics_snapshot(work->metrics, work->pause, &scans, &tickets);
    return NULL;
}
int main(int argc, char **argv) {
    hub_metrics metrics;
    if (metrics_init(&metrics))
        return 2;
    if (argc == 2 && strcmp(argv[1], "--order") == 0) {
        unsigned scans, tickets;
        metrics_record(&metrics, NULL);
        metrics_snapshot(&metrics, NULL, &scans, &tickets);
        printf("scans=%u tickets=%u\n", scans, tickets);
        return 0;
    }
    pthread_barrier_t pause;
    if (pthread_barrier_init(&pause, NULL, 2))
        return 2;
    task work = {.metrics = &metrics, .pause = &pause};
    pthread_t a, b;
    if (pthread_create(&a, NULL, record, &work) || pthread_create(&b, NULL, snapshot, &work))
        return 2;
    if (pthread_join(a, NULL) || pthread_join(b, NULL))
        return 2;
    puts("completed without deadlock");
    return 0;
}
