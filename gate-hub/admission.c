#define _POSIX_C_SOURCE 200809L
#include "admission.h"
#include <sched.h>

int admission_init(admission *ticket) {
    ticket->entered = false;
    return pthread_mutex_init(&ticket->lock, NULL);
}

bool admission_scan(admission *ticket) {
    if (ticket->entered)
        return false;
    sched_yield();
    ticket->entered = true;
    return true;
}

void admission_destroy(admission *ticket) { (void)pthread_mutex_destroy(&ticket->lock); }
