#ifndef GATE_HUB_QUEUE_H
#define GATE_HUB_QUEUE_H
#include <netinet/in.h>
#include <pthread.h>
#include <stddef.h>

enum { QUEUE_STORAGE = 64 };
typedef struct {
    int fd;
    struct sockaddr_in address;
} accepted_client;
typedef struct {
    accepted_client sockets[QUEUE_STORAGE];
    size_t head, tail, count;
    size_t capacity;
    void (*depth)(size_t);
    pthread_mutex_t mutex;
    pthread_cond_t not_empty, not_full;
} queue;

int queue_init(queue *q, size_t capacity, void (*depth)(size_t));
int queue_put(queue *q, accepted_client accepted);
/* Returns 1 when full, leaving the connection with the caller; -1 on error. */
int queue_try_put(queue *q, accepted_client accepted);
int queue_get(queue *q, accepted_client *accepted);
#endif
