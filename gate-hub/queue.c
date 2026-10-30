#include "queue.h"
#include <errno.h>
#include <unistd.h>

int queue_init(queue *q, size_t capacity, void (*depth)(size_t)) {
    if (!capacity || capacity > QUEUE_STORAGE) {
        errno = EINVAL;
        return -1;
    }
    q->capacity = capacity;
    q->depth = depth;
    if (pthread_mutex_init(&q->mutex, NULL) != 0)
        return -1;
    if (pthread_cond_init(&q->not_empty, NULL) != 0) {
        pthread_mutex_destroy(&q->mutex);
        return -1;
    }
    if (pthread_cond_init(&q->not_full, NULL) != 0) {
        pthread_cond_destroy(&q->not_empty);
        pthread_mutex_destroy(&q->mutex);
        return -1;
    }
    return 0;
}

int queue_put(queue *q, accepted_client accepted) {
    if (pthread_mutex_lock(&q->mutex) != 0)
        return -1;
    while (q->count == q->capacity)
        if (pthread_cond_wait(&q->not_full, &q->mutex) != 0) {
            pthread_mutex_unlock(&q->mutex);
            return -1;
        }
    q->sockets[q->tail] = accepted;
    q->tail = (q->tail + 1) % q->capacity;
    ++q->count;
    if (q->depth)
        q->depth(q->count);
    int result = pthread_cond_signal(&q->not_empty);
    if (pthread_mutex_unlock(&q->mutex) != 0)
        return -1;
    return result == 0 ? 0 : -1;
}

int queue_try_put(queue *q, accepted_client accepted) {
    if (pthread_mutex_lock(&q->mutex) != 0)
        return -1;
    if (q->count == q->capacity) {
        if (pthread_mutex_unlock(&q->mutex) != 0)
            return -1;
        return 1;
    }
    q->sockets[q->tail] = accepted;
    q->tail = (q->tail + 1) % q->capacity;
    ++q->count;
    if (q->depth)
        q->depth(q->count);
    int result = pthread_cond_signal(&q->not_empty);
    if (pthread_mutex_unlock(&q->mutex) != 0)
        return -1;
    return result == 0 ? 0 : -1;
}

int queue_get(queue *q, accepted_client *accepted) {
    if (pthread_mutex_lock(&q->mutex) != 0)
        return -1;
    while (q->count == 0)
        if (pthread_cond_wait(&q->not_empty, &q->mutex) != 0) {
            pthread_mutex_unlock(&q->mutex);
            return -1;
        }
    *accepted = q->sockets[q->head];
    q->head = (q->head + 1) % q->capacity;
    --q->count;
    if (q->depth)
        q->depth(q->count);
    int result = pthread_cond_signal(&q->not_full);
    if (pthread_mutex_unlock(&q->mutex) != 0 || result != 0) {
        close(accepted->fd);
        return -1;
    }
    return 0;
}
