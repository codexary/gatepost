#define _POSIX_C_SOURCE 200809L
#include "admission.h"
#include "log.h"

int admission_init(admission *ticket, admission_mode mode) {
    if (mode != ADMISSION_MUTEX && mode != ADMISSION_CAS)
        return -1;
    ticket->mode = mode;
    atomic_init(&ticket->entered, false);
    pthread_mutexattr_t attrs;
    if (pthread_mutexattr_init(&attrs) != 0)
        return -1;
    int result = pthread_mutexattr_settype(&attrs, PTHREAD_MUTEX_ERRORCHECK);
    if (result == 0)
        result = pthread_mutex_init(&ticket->lock, &attrs);
    if (pthread_mutexattr_destroy(&attrs) != 0)
        return -1;
    return result == 0 ? 0 : -1;
}

admission_result admission_scan_as(admission *ticket, admission_mode mode) {
    if (mode != ticket->mode)
        return ADMISSION_ERROR;
    if (mode == ADMISSION_CAS) {
        bool expected = false;
        return atomic_compare_exchange_strong_explicit(&ticket->entered, &expected, true,
                                                       memory_order_acq_rel, memory_order_acquire)
                   ? ADMISSION_ACCEPT
                   : ADMISSION_REJECT;
    }
    if (pthread_mutex_lock(&ticket->lock) != 0)
        return ADMISSION_ERROR;
    bool entered = atomic_load_explicit(&ticket->entered, memory_order_relaxed);
    if (!entered)
        atomic_store_explicit(&ticket->entered, true, memory_order_relaxed);
    if (pthread_mutex_unlock(&ticket->lock) != 0)
        gate_log("ERROR", "admission_unlock_failed", "state=after_decision");
    return entered ? ADMISSION_REJECT : ADMISSION_ACCEPT;
}

admission_result admission_scan(admission *ticket) {
    return admission_scan_as(ticket, ticket->mode);
}
void admission_destroy(admission *ticket) { (void)pthread_mutex_destroy(&ticket->lock); }
