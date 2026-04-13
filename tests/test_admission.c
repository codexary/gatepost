#define _POSIX_C_SOURCE 200809L
#include "admission.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

enum { SCANNERS = 32, ROUNDS = 1000 };
typedef struct {
    admission *ticket;
    pthread_barrier_t *start;
    int accepted;
    bool cas;
} worker;
static void *scan(void *arg) {
    worker *w = arg;
    (void)pthread_barrier_wait(w->start);
    w->accepted = w->cas ? admission_scan_cas(w->ticket) : admission_scan(w->ticket);
    return NULL;
}
int main(void) {
    for (int round = 0; round < ROUNDS * 2; ++round) {
        admission ticket;
        pthread_barrier_t start;
        if (admission_init(&ticket) || pthread_barrier_init(&start, NULL, SCANNERS))
            return 2;
        pthread_t threads[SCANNERS];
        worker workers[SCANNERS];
        for (int i = 0; i < SCANNERS; ++i) {
            workers[i] =
                (worker){.ticket = &ticket, .start = &start, .accepted = 0, .cas = round >= ROUNDS};
            if (pthread_create(&threads[i], NULL, scan, &workers[i]))
                return 2;
        }
        int accepted = 0;
        for (int i = 0; i < SCANNERS; ++i) {
            if (pthread_join(threads[i], NULL))
                return 2;
            accepted += workers[i].accepted;
        }
        if (pthread_barrier_destroy(&start) || pthread_mutex_destroy(&ticket.lock))
            return 2;
        if (accepted != 1) {
            printf("round=%d accepted=%d expected=1\n", round, accepted);
            return 1;
        }
    }
    puts("rounds=1000 mutex+1000 cas accepted=1 each");
    return 0;
}
