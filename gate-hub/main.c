#define _POSIX_C_SOURCE 200809L
#include "admission.h"
#include "alert.h"
#include "log.h"
#include "metrics.h"
#include "prometheus.h"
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
#include <time.h>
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
    admission *entries;
    size_t initialized;
    admission_mode admission_mode;
    hub_metrics metrics;
    gate_watch watch;
    queue work;
} hub;
typedef struct {
    hub *owner;
    int fd;
} client;

static long long timestamp_us(clockid_t clock) {
    struct timespec value;
    if (clock_gettime(clock, &value) != 0)
        return 0;
    return (long long)value.tv_sec * 1000000 + value.tv_nsec / 1000;
}

static void log_connection(const char *event, const char *gate, const char *peer) {
    flockfile(stderr);
    (void)fprintf(stderr, "time=%lld level=INFO event=%s gate=%s peer=%s\n",
                  timestamp_us(CLOCK_REALTIME), event, gate, peer);
    funlockfile(stderr);
}

static void log_scan(const char *gate, const char *ticket, const char *result, long long started) {
    flockfile(stderr);
    (void)fprintf(stderr,
                  "time=%lld level=INFO event=scan gate=%s ticket=%s result=%s decision_us=%lld\n",
                  timestamp_us(CLOCK_REALTIME), gate, ticket, result,
                  timestamp_us(CLOCK_MONOTONIC) - started);
    funlockfile(stderr);
}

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

/* A bounded line makes requests easy to inspect and reject before parsing. */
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
    char gate[64] = "unknown";
    char peer[INET6_ADDRSTRLEN + 8] = "unknown";
    struct sockaddr_storage address;
    socklen_t address_length = sizeof address;
    if (getpeername(fd, (struct sockaddr *)&address, &address_length) == 0) {
        const void *ip = NULL;
        unsigned port = 0;
        if (address.ss_family == AF_INET) {
            const struct sockaddr_in *v4 = (const struct sockaddr_in *)&address;
            ip = &v4->sin_addr;
            port = ntohs(v4->sin_port);
        } else if (address.ss_family == AF_INET6) {
            const struct sockaddr_in6 *v6 = (const struct sockaddr_in6 *)&address;
            ip = &v6->sin6_addr;
            port = ntohs(v6->sin6_port);
        }
        if (ip) {
            char host[INET6_ADDRSTRLEN];
            if (inet_ntop(address.ss_family, ip, host, sizeof host))
                (void)snprintf(peer, sizeof peer, "%s:%u", host, port);
        }
    }
    log_connection("connection_open", gate, peer);
    prometheus_connection(gate, 1);
    int result;
    while ((result = read_line(fd, line, sizeof line)) == 1) {
        if (strncmp(line, "LOOKUP ", 7) == 0) {
            const char *ticket = line + 7;
            if (!*ticket || strlen(ticket) > GATE_BARCODE_MAX)
                break;
            if (pthread_mutex_lock(&owner->metrics.store_lock) != 0)
                break;
            bool found = gate_store_find(&owner->store, ticket) != NULL;
            if (pthread_mutex_unlock(&owner->metrics.store_lock) != 0)
                break;
            if (send_all(fd, found ? "FOUND\n" : "MISSING\n") != 0)
                break;
        } else if (strncmp(line, "SCAN ", 5) == 0) {
            long long started = timestamp_us(CLOCK_MONOTONIC);
            char *ticket = line + 5;
            char *space = strchr(ticket, ' ');
            if (space) {
                *space = '\0';
                if (!*ticket || strlen(ticket) >= sizeof gate)
                    break;
                prometheus_connection(gate, -1);
                memcpy(gate, ticket, strlen(ticket) + 1);
                prometheus_connection(gate, 1);
                ticket = space + 1;
            }
            if (!*ticket || strlen(ticket) > GATE_BARCODE_MAX) {
                log_scan(gate, ticket, "ERROR", started);
                prometheus_scan(gate, "error",
                                (double)(timestamp_us(CLOCK_MONOTONIC) - started) / 1000000.0);
                break;
            }
            if (pthread_mutex_lock(&owner->metrics.store_lock) != 0)
                break;
            gate_ticket *found = gate_store_find(&owner->store, ticket);
            admission_result decision =
                found ? admission_scan(&owner->entries[found - owner->store.items])
                      : ADMISSION_REJECT;
            if (pthread_mutex_unlock(&owner->metrics.store_lock) != 0)
                break;
            const char *reply = decision == ADMISSION_ERROR    ? "ERROR\n"
                                : decision == ADMISSION_ACCEPT ? "ACCEPT\n"
                                                               : "REJECT\n";
            if (metrics_record(&owner->metrics, NULL) != 0)
                gate_log("ERROR", "metrics_record", "state=failed total=%u",
                         atomic_load(&owner->metrics.record_failures));
            prometheus_scan(gate,
                            decision == ADMISSION_ERROR    ? "error"
                            : decision == ADMISSION_ACCEPT ? "accept"
                            : !found                       ? "reject_unknown"
                                                           : "reject_used",
                            (double)(timestamp_us(CLOCK_MONOTONIC) - started) / 1000000.0);
            log_scan(gate, ticket,
                     decision == ADMISSION_ERROR    ? "ERROR"
                     : decision == ADMISSION_ACCEPT ? "ACCEPT"
                                                    : "REJECT",
                     started);
            if (send_all(fd, reply) != 0)
                break;
        } else if (strcmp(line, "STATS") == 0 || strncmp(line, "STATS ", 6) == 0) {
            if (line[5] == ' ' && line[6]) {
                if (strlen(line + 6) >= sizeof gate)
                    break;
                prometheus_connection(gate, -1);
                memcpy(gate, line + 6, strlen(line + 6) + 1);
                prometheus_connection(gate, 1);
                prometheus_stats(gate);
            }
            if (getenv("GATEPOST_ALERTS") && line[5] == ' ' &&
                gate_watch_seen(&owner->watch, line + 6) != 0)
                break;
            unsigned scans, tickets;
            char reply[64];
            if (metrics_snapshot(&owner->metrics, NULL, &scans, &tickets) != 0) {
                if (send_all(fd, "ERROR\n") != 0)
                    break;
                continue;
            }
            if (snprintf(reply, sizeof reply, "scans=%u tickets=%u\n", scans, tickets) < 0 ||
                send_all(fd, reply) != 0)
                break;
        } else
            break;
    }
    (void)result;
    log_connection("connection_close", gate, peer);
    prometheus_connection(gate, -1);
    if (close(fd) != 0)
        gate_log_errno("close_client");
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

static int queue_put(queue *q, int fd) {
    if (pthread_mutex_lock(&q->mutex) != 0)
        return -1;
    while (q->count == QUEUE_SIZE)
        if (pthread_cond_wait(&q->not_full, &q->mutex) != 0) {
            pthread_mutex_unlock(&q->mutex);
            return -1;
        }
    q->sockets[q->tail] = fd;
    q->tail = (q->tail + 1) % QUEUE_SIZE;
    ++q->count;
    prometheus_queue(q->count);
    int result = pthread_cond_signal(&q->not_empty);
    if (pthread_mutex_unlock(&q->mutex) != 0)
        return -1;
    return result == 0 ? 0 : -1;
}

static int queue_get(queue *q) {
    if (pthread_mutex_lock(&q->mutex) != 0)
        return -1;
    while (q->count == 0)
        if (pthread_cond_wait(&q->not_empty, &q->mutex) != 0) {
            pthread_mutex_unlock(&q->mutex);
            return -1;
        }
    int fd = q->sockets[q->head];
    q->head = (q->head + 1) % QUEUE_SIZE;
    --q->count;
    prometheus_queue(q->count);
    int result = pthread_cond_signal(&q->not_full);
    if (pthread_mutex_unlock(&q->mutex) != 0 || result != 0) {
        close(fd);
        return -1;
    }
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

int dc_probe_start(void);
int status_start(const char *path);
int hub_sync_start(void);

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
    owner.admission_mode = ADMISSION_MUTEX;
    int listener = -1;
    if (gate_store_load(&owner.store, argv[1]) != 0) {
        gate_log_errno("tickets");
        return 1;
    }
    owner.entries = calloc(owner.store.count ? owner.store.count : 1, sizeof *owner.entries);
    if (!owner.entries) {
        gate_log_errno("calloc");
        goto finish;
    }
    for (size_t i = 0; i < owner.store.count; ++i) {
        if (admission_init(&owner.entries[i], owner.admission_mode) != 0) {
            gate_log_errno("admission_init");
            goto finish;
        }
        ++owner.initialized;
    }
    if (metrics_init(&owner.metrics) != 0) {
        gate_log_errno("metrics_init");
        goto finish;
    }
    owner.metrics.tickets = (unsigned)owner.store.count;
    if (getenv("GATEPOST_ALERTS") &&
        gate_watch_start(&owner.watch, getenv("GATEPOST_HUB_CONFIG")) != 0) {
        gate_log_errno("gate_watch_start");
        goto finish;
    }
    if (getenv("GATEPOST_STATUS") && status_start(argv[1]) != 0) {
        perror("status_start");
        goto finish;
    }
    if (getenv("GATEPOST_SYNC") && hub_sync_start() != 0) {
        perror("hub_sync_start");
        goto finish;
    }
    if (getenv("GATEPOST_DC_PROBE") && dc_probe_start() != 0) {
        gate_log_errno("dc_probe_start");
        goto finish;
    }
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        gate_log_errno("signal");
        goto finish;
    }
    listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) {
        gate_log_errno("socket");
        goto finish;
    }
    int reuse = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) != 0) {
        gate_log_errno("setsockopt");
        goto finish;
    }
    bool pooled = strcmp(argv[3], "pool") == 0;
    if (pooled) {
        if (queue_init(&owner.work) != 0) {
            gate_log_errno("queue_init");
            goto finish;
        }
        for (int i = 0; i < WORKERS; ++i) {
            pthread_t thread;
            int rc = pthread_create(&thread, NULL, pool_worker, &owner);
            if (rc) {
                errno = rc;
                gate_log_errno("pthread_create");
                goto finish;
            }
            rc = pthread_detach(thread);
            if (rc) {
                errno = rc;
                gate_log_errno("pthread_detach");
                goto finish;
            }
        }
    }
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port)};
    address.sin_addr.s_addr = htonl(getenv("GATEPOST_LISTEN_ALL") ? INADDR_ANY : 0x7f000001U);
    if (bind(listener, (struct sockaddr *)&address, sizeof address) != 0 ||
        listen(listener, 128) != 0) {
        gate_log_errno("bind_listen");
        goto finish;
    }
    printf("listening=%s:%ld mode=%s workers=%d queue=%d\n",
           getenv("GATEPOST_LISTEN_ALL") ? "0.0.0.0" : "127.0.0.1", port, argv[3],
           pooled ? WORKERS : 0, pooled ? QUEUE_SIZE : 0);
    if (fflush(stdout) != 0)
        goto finish;
    for (;;) {
        int fd = accept(listener, NULL, NULL);
        if (fd < 0) {
            if (errno == EINTR)
                continue;
            gate_log_errno("accept");
            goto finish;
        }
        if (pooled) {
            if (queue_put(&owner.work, fd) != 0) {
                close(fd);
                goto finish;
            }
        } else {
            client *connection = malloc(sizeof *connection);
            if (!connection) {
                gate_log_errno("malloc");
                close(fd);
                goto finish;
            }
            *connection = (client){.owner = &owner, .fd = fd};
            pthread_t thread;
            int rc = pthread_create(&thread, NULL, connection_thread, connection);
            if (rc) {
                errno = rc;
                gate_log_errno("pthread_create");
                close(fd);
                free(connection);
                goto finish;
            }
            rc = pthread_detach(thread);
            if (rc) {
                errno = rc;
                gate_log_errno("pthread_detach");
                goto finish;
            }
        }
    }
finish:
    if (listener >= 0)
        (void)close(listener);
    /* Keep worker-owned state live until process exit. */
    exit(1);
}
