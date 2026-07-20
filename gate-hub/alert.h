#ifndef GATE_ALERT_H
#define GATE_ALERT_H
#include <pthread.h>
#include <time.h>
typedef struct {
    pthread_mutex_t lock;
    time_t seen[2];
    int alerted[2];
} gate_watch;
int gate_watch_start(gate_watch *watch);
void gate_watch_seen(gate_watch *watch, int gate_index);
#endif
