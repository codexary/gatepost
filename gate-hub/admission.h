#ifndef GATE_HUB_ADMISSION_H
#define GATE_HUB_ADMISSION_H
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
typedef struct {
    bool entered;
    atomic_bool entered_atomic;
    pthread_mutex_t lock;
} admission;
int admission_init(admission *ticket);
bool admission_scan(admission *ticket);
bool admission_scan_cas(admission *ticket);
void admission_destroy(admission *ticket);
#endif
