#define _POSIX_C_SOURCE 200809L
#include "tickets.h"
#include <arpa/inet.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

enum { LINE_SIZE = 128, QUEUE_SIZE = 64, WORKERS = 8 };
typedef struct {
    int sockets[QUEUE_SIZE];
    size_t head, tail, count;
    pthread_mutex_t mutex;
    pthread_cond_t not_empty, not_full;
} queue;
typedef struct {
    gate_store store;
    queue work;
} hub;
typedef struct {
    hub *owner;
    int fd;
} client;

static int send_all(int fd, const char *message) {
    size_t left = strlen(message);
    while (left) {
        ssize_t n = send(fd, message, left, 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        message += n;
        left -= (size_t)n;
    }
    return 0;
}

/* One byte at a time keeps this temporary line protocol easy to inspect. */
static int read_line(int fd, char *line, size_t capacity) {
    size_t used = 0;
    while (used + 1 < capacity) {
        char c;
        ssize_t n = recv(fd, &c, 1, 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return n == 0 && used == 0 ? 0 : -1;
        if (c == '\n') {
            line[used] = '\0';
            return 1;
        }
        if (c == '\r')
            return -1;
        line[used++] = c;
    }
    return -1;
}

static void serve(hub *owner, int fd) {
    char line[LINE_SIZE] = {0};
    int result;
    while ((result = read_line(fd, line, sizeof line)) == 1) {
        if (strncmp(line, "LOOKUP ", 7) == 0) {
            const char *ticket = line + 7;
            if (!*ticket || strlen(ticket) > GATE_BARCODE_MAX)
                break;
            if (send_all(fd, gate_store_find(&owner->store, ticket) ? "FOUND\n" : "MISSING\n") != 0)
                break;
        } else if (strncmp(line, "SCAN ", 5) == 0) {
            const char *ticket = line + 5;
            if (!*ticket || strlen(ticket) > GATE_BARCODE_MAX)
                break;
            if (send_all(fd, gate_store_find(&owner->store, ticket) ? "RECORDED\n" : "MISSING\n") !=
                0)
                break;
        } else
            break;
    }
    (void)result;
    if (close(fd) != 0)
        perror("close client");
}

static void *connection_thread(void *argument) {
    client *connection = argument;
    serve(connection->owner, connection->fd);
    free(connection);
    return NULL;
}

static int queue_init(queue *q) {
    if (pthread_mutex_init(&q->mutex, NULL) != 0)
        return -1;
    if (pthread_cond_init(&q->not_empty, NULL) != 0)
        return -1;
    if (pthread_cond_init(&q->not_full, NULL) != 0)
        return -1;
    return 0;
}

static int queue_put(queue *q, int fd) {
    if (pthread_mutex_lock(&q->mutex) != 0)
        return -1;
    while (q->count == QUEUE_SIZE)
        if (pthread_cond_wait(&q->not_full, &q->mutex) != 0)
            return -1;
    q->sockets[q->tail] = fd;
    q->tail = (q->tail + 1) % QUEUE_SIZE;
    ++q->count;
    if (pthread_cond_signal(&q->not_empty) != 0)
        return -1;
    return pthread_mutex_unlock(&q->mutex);
}

static int queue_get(queue *q) {
    if (pthread_mutex_lock(&q->mutex) != 0)
        return -1;
    while (q->count == 0)
        if (pthread_cond_wait(&q->not_empty, &q->mutex) != 0)
            return -1;
    int fd = q->sockets[q->head];
    q->head = (q->head + 1) % QUEUE_SIZE;
    --q->count;
    if (pthread_cond_signal(&q->not_full) != 0 || pthread_mutex_unlock(&q->mutex) != 0)
        return -1;
    return fd;
}

static void *pool_worker(void *argument) {
    hub *owner = argument;
    for (;;) {
        int fd = queue_get(&owner->work);
        if (fd < 0)
            break;
        serve(owner, fd);
    }
    return NULL;
}

int main(int argc, char **argv) {
    if (argc != 4 || (strcmp(argv[3], "per-connection") != 0 && strcmp(argv[3], "pool") != 0)) {
        fprintf(stderr, "usage: gate-hub TICKETS PORT per-connection|pool\n");
        return 2;
    }
    char *end = NULL;
    errno = 0;
    long port = strtol(argv[2], &end, 10);
    if (errno || !end || *end || port < 1 || port > 65535)
        return 2;
    hub owner = {0};
    if (gate_store_load(&owner.store, argv[1]) != 0) {
        perror("tickets");
        return 1;
    }
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return 1;
    }
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) {
        perror("socket");
        return 1;
    }
    int reuse = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) != 0) {
        perror("setsockopt");
        return 1;
    }
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port)};
    address.sin_addr.s_addr = htonl(0x7f000001U);
    if (bind(listener, (struct sockaddr *)&address, sizeof address) != 0 ||
        listen(listener, 128) != 0) {
        perror("bind/listen");
        return 1;
    }
    bool pooled = strcmp(argv[3], "pool") == 0;
    if (pooled) {
        if (queue_init(&owner.work) != 0) {
            perror("queue init");
            return 1;
        }
        for (int i = 0; i < WORKERS; ++i) {
            pthread_t thread;
            int rc = pthread_create(&thread, NULL, pool_worker, &owner);
            if (rc) {
                errno = rc;
                perror("pthread_create");
                return 1;
            }
            rc = pthread_detach(thread);
            if (rc) {
                errno = rc;
                perror("pthread_detach");
                return 1;
            }
        }
    }
    printf("listening=127.0.0.1:%ld mode=%s workers=%d queue=%d\n", port, argv[3],
           pooled ? WORKERS : 0, pooled ? QUEUE_SIZE : 0);
    if (fflush(stdout) != 0)
        return 1;
    for (;;) {
        int fd = accept(listener, NULL, NULL);
        if (fd < 0) {
            if (errno == EINTR)
                continue;
            perror("accept");
            return 1;
        }
        if (pooled) {
            if (queue_put(&owner.work, fd) != 0)
                return 1;
        } else {
            client *connection = malloc(sizeof *connection);
            if (!connection) {
                perror("malloc");
                return 1;
            }
            *connection = (client){.owner = &owner, .fd = fd};
            pthread_t thread;
            int rc = pthread_create(&thread, NULL, connection_thread, connection);
            if (rc) {
                errno = rc;
                perror("pthread_create");
                return 1;
            }
            rc = pthread_detach(thread);
            if (rc) {
                errno = rc;
                perror("pthread_detach");
                return 1;
            }
        }
    }
}
