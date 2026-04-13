#define _POSIX_C_SOURCE 200809L
#include "admission.h"

int admission_init(admission *ticket) {
    ticket->entered = false;
    atomic_init(&ticket->entered_atomic, false);
    return pthread_mutex_init(&ticket->lock, NULL);
}

bool admission_scan(admission *ticket) {
    if (pthread_mutex_lock(&ticket->lock) != 0)
        return false;
    bool admitted = !ticket->entered;
    if (admitted)
        ticket->entered = true;
    if (pthread_mutex_unlock(&ticket->lock) != 0)
        return false;
    return admitted;
}

bool admission_scan_cas(admission *ticket) {
    bool expected = false;
    return atomic_compare_exchange_strong_explicit(&ticket->entered_atomic, &expected, true,
                                                   memory_order_acq_rel, memory_order_acquire);
}

void admission_destroy(admission *ticket) { (void)pthread_mutex_destroy(&ticket->lock); }
