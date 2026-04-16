#ifndef GATE_HUB_ADMISSION_H
#define GATE_HUB_ADMISSION_H
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
typedef enum { ADMISSION_MUTEX, ADMISSION_CAS } admission_mode;
typedef enum { ADMISSION_ERROR = -1, ADMISSION_REJECT = 0, ADMISSION_ACCEPT = 1 } admission_result;
typedef struct {
    atomic_bool entered;
    pthread_mutex_t lock;
    admission_mode mode;
} admission;
int admission_init(admission *ticket, admission_mode mode);
admission_result admission_scan(admission *ticket);
admission_result admission_scan_as(admission *ticket, admission_mode mode);
void admission_destroy(admission *ticket);
#endif
