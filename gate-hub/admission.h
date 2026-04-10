#ifndef GATE_HUB_ADMISSION_H
#define GATE_HUB_ADMISSION_H
#include <pthread.h>
#include <stdbool.h>
typedef struct {
    bool entered;
    pthread_mutex_t lock;
} admission;
int admission_init(admission *ticket);
bool admission_scan(admission *ticket);
void admission_destroy(admission *ticket);
#endif
