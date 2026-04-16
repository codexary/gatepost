#define _POSIX_C_SOURCE 200809L
#include "admission.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

enum { SCANNERS = 32, ROUNDS = 1000 };
typedef struct {
    admission *ticket;
    pthread_barrier_t *start;
    admission_result result;
} worker;
static void *scan(void *arg) {
    worker *w = arg;
    (void)pthread_barrier_wait(w->start);
    w->result = admission_scan(w->ticket);
    return NULL;
}
int main(void) {
    admission blocked;
    if (admission_init(&blocked, ADMISSION_MUTEX) != 0)
        return 2;
    if (pthread_mutex_lock(&blocked.lock) != 0)
        return 2;
    if (admission_scan(&blocked) != ADMISSION_ERROR)
        return 1;
    if (pthread_mutex_unlock(&blocked.lock) != 0)
        return 2;
    if (admission_scan(&blocked) != ADMISSION_ACCEPT)
        return 1;
    admission_destroy(&blocked);
    for (int round = 0; round < ROUNDS * 2; ++round) {
        admission ticket;
        pthread_barrier_t start;
        admission_mode mode = round >= ROUNDS ? ADMISSION_CAS : ADMISSION_MUTEX;
        if (admission_init(&ticket, mode) || pthread_barrier_init(&start, NULL, SCANNERS))
            return 2;
        if (admission_scan_as(&ticket, mode == ADMISSION_CAS ? ADMISSION_MUTEX : ADMISSION_CAS) !=
            ADMISSION_ERROR)
            return 1;
        pthread_t threads[SCANNERS];
        worker workers[SCANNERS];
        for (int i = 0; i < SCANNERS; ++i) {
            workers[i] = (worker){.ticket = &ticket, .start = &start, .result = ADMISSION_ERROR};
            if (pthread_create(&threads[i], NULL, scan, &workers[i]))
                return 2;
        }
        int accepted = 0;
        for (int i = 0; i < SCANNERS; ++i) {
            if (pthread_join(threads[i], NULL))
                return 2;
            if (workers[i].result == ADMISSION_ERROR)
                return 2;
            accepted += workers[i].result == ADMISSION_ACCEPT;
        }
        if (pthread_barrier_destroy(&start))
            return 2;
        admission_destroy(&ticket);
        if (accepted != 1) {
            printf("round=%d accepted=%d expected=1\n", round, accepted);
            return 1;
        }
    }
    puts("rounds=1000 mutex+1000 cas accepted=1 each");
    return 0;
}
