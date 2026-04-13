#define _POSIX_C_SOURCE 200809L
#include "admission.h"
#include <pthread.h>
#include <stdio.h>
#include <time.h>

enum { THREADS = 8, ATTEMPTS = 100000 };
typedef struct {
    admission *ticket;
    int cas;
} task;
static void *run(void *argument) {
    task *work = argument;
    for (int i = 0; i < ATTEMPTS; ++i)
        if (work->cas)
            (void)admission_scan_cas(work->ticket);
        else
            (void)admission_scan(work->ticket);
    return NULL;
}
static double seconds(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t))
        return -1;
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}
int main(void) {
    for (int cas = 0; cas <= 1; ++cas) {
        admission ticket;
        pthread_t threads[THREADS];
        task work = {.ticket = &ticket, .cas = cas};
        if (admission_init(&ticket))
            return 1;
        double start = seconds();
        for (int i = 0; i < THREADS; ++i)
            if (pthread_create(&threads[i], NULL, run, &work))
                return 1;
        for (int i = 0; i < THREADS; ++i)
            if (pthread_join(threads[i], NULL))
                return 1;
        double elapsed = seconds() - start;
        printf("mode=%s threads=%d attempts=%d elapsed_s=%.6f attempts_per_s=%.0f\n",
               cas ? "cas" : "mutex", THREADS, THREADS * ATTEMPTS, elapsed,
               THREADS * ATTEMPTS / elapsed);
        admission_destroy(&ticket);
    }
    return 0;
}
