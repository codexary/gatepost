#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

enum { DC_TTL_SECONDS = 5, STALE_LIMIT_SECONDS = 30, DNS_DEADLINE_MS = 1000 };
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t done;
    bool busy, complete;
    int result;
    struct sockaddr_in *addresses;
    size_t count;
    char host[128], port[6];
} resolver;
static resolver dns = {.lock = PTHREAD_MUTEX_INITIALIZER, .done = PTHREAD_COND_INITIALIZER};

static void *resolve_worker(void *unused) {
    (void)unused;
    struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    struct addrinfo *answer = NULL;
    int rc = getaddrinfo(dns.host, dns.port, &hints, &answer);
    size_t count = 0;
    for (struct addrinfo *it = answer; it; it = it->ai_next)
        if (it->ai_family == AF_INET && it->ai_addrlen >= sizeof(struct sockaddr_in))
            ++count;
    struct sockaddr_in *copy = count ? calloc(count, sizeof *copy) : NULL;
    if (count && !copy)
        rc = EAI_MEMORY;
    if (copy) {
        size_t i = 0;
        for (struct addrinfo *it = answer; it; it = it->ai_next)
            if (it->ai_family == AF_INET && it->ai_addrlen >= sizeof(struct sockaddr_in))
                copy[i++] = *(struct sockaddr_in *)it->ai_addr;
    }
    if (answer)
        freeaddrinfo(answer);
    if (pthread_mutex_lock(&dns.lock) != 0) {
        free(copy);
        return NULL;
    }
    dns.addresses = copy;
    dns.count = copy ? count : 0;
    dns.result = rc;
    dns.complete = true;
    dns.busy = false;
    (void)pthread_cond_signal(&dns.done);
    (void)pthread_mutex_unlock(&dns.lock);
    return NULL;
}

static int resolve_dc(struct sockaddr_in **addresses, size_t *count) {
    if (pthread_mutex_lock(&dns.lock) != 0)
        return -1;
    if (!dns.busy && !dns.complete) {
        const char *host = getenv("GATEPOST_DC_HOST");
        if (!host)
            host = "api.elsworne.example";
        if (strlen(host) >= sizeof dns.host) {
            (void)pthread_mutex_unlock(&dns.lock);
            return -1;
        }
        memcpy(dns.host, host, strlen(host) + 1);
        memcpy(dns.port, "8080", 5);
        dns.busy = true;
        pthread_t thread;
        int rc = pthread_create(&thread, NULL, resolve_worker, NULL);
        if (rc != 0) {
            dns.busy = false;
            (void)pthread_mutex_unlock(&dns.lock);
            return -1;
        }
        rc = pthread_detach(thread);
        if (rc != 0) {
            /* The worker still runs and clears busy when it finishes; wait for it as usual. */
            fprintf(stderr, "dc_dns_detach errno=%d\n", rc);
        }
    }
    struct timespec until;
    if (clock_gettime(CLOCK_REALTIME, &until) != 0) {
        (void)pthread_mutex_unlock(&dns.lock);
        return -1;
    }
    until.tv_nsec += DNS_DEADLINE_MS * 1000000L;
    until.tv_sec += until.tv_nsec / 1000000000L;
    until.tv_nsec %= 1000000000L;
    while (!dns.complete) {
        int rc = pthread_cond_timedwait(&dns.done, &dns.lock, &until);
        if (rc == ETIMEDOUT) {
            fprintf(stderr, "dc DNS timeout after %d ms\n", DNS_DEADLINE_MS);
            (void)pthread_mutex_unlock(&dns.lock);
            return -1;
        }
        if (rc != 0) {
            (void)pthread_mutex_unlock(&dns.lock);
            return -1;
        }
    }
    int result = dns.result;
    *addresses = dns.addresses;
    *count = dns.count;
    dns.addresses = NULL;
    dns.count = 0;
    dns.complete = false;
    (void)pthread_mutex_unlock(&dns.lock);
    if (result || !*count) {
        fprintf(stderr, "dc DNS: %s\n", gai_strerror(result ? result : EAI_NONAME));
        free(*addresses);
        *addresses = NULL;
        return -1;
    }
    return 0;
}

static int connect_dc(const struct sockaddr_in *address) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    struct timeval timeout = {.tv_sec = 2};
    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout) != 0) {
        (void)close(fd);
        return -1;
    }
    int rc = connect(fd, (const struct sockaddr *)address, sizeof *address);
    int saved_errno = errno;
    if (close(fd) != 0)
        perror("dc close");
    errno = saved_errno;
    return rc;
}

static void *probe(void *unused) {
    (void)unused;
    struct sockaddr_in *addresses = NULL;
    size_t count = 0;
    struct sockaddr_in last_address = {0};
    time_t resolved_at = 0, last_good = 0;
    for (;;) {
        time_t now = time(NULL);
        if (now == (time_t)-1)
            break;
        if (!resolved_at || now - resolved_at >= DC_TTL_SECONDS) {
            struct sockaddr_in *next = NULL;
            size_t next_count = 0;
            if (resolve_dc(&next, &next_count) == 0) {
                free(addresses);
                addresses = next;
                count = next_count;
                resolved_at = now;
                last_good = now;
                char ip[INET_ADDRSTRLEN];
                for (size_t i = 0; i < count; ++i)
                    if (inet_ntop(AF_INET, &addresses[i].sin_addr, ip, sizeof ip))
                        fprintf(stderr, "dc resolved=%s ttl=%d\n", ip, DC_TTL_SECONDS);
            } else if (!last_good || now - last_good > STALE_LIMIT_SECONDS) {
                fprintf(stderr, "ALERT dc DNS unavailable; stale address expired\n");
                free(addresses);
                addresses = NULL;
                count = 0;
                resolved_at = 0;
                sleep(3);
                continue;
            } else {
                fprintf(stderr,
                        "ALERT dc DNS unavailable; using last good for at most %d seconds\n",
                        STALE_LIMIT_SECONDS);
            }
        }
        bool connected = false;
        for (size_t i = 0; i < count; ++i) {
            char ip[INET_ADDRSTRLEN] = {0};
            (void)inet_ntop(AF_INET, &addresses[i].sin_addr, ip, sizeof ip);
            if (connect_dc(&addresses[i]) == 0) {
                fprintf(stderr, "dc connected=%s\n", ip);
                last_address = addresses[i];
                connected = true;
                break;
            }
            fprintf(stderr, "dc connect_failed=%s errno=%d\n", ip, errno);
        }
        if (!connected && !count && last_good && now - last_good <= STALE_LIMIT_SECONDS &&
            connect_dc(&last_address) == 0) {
            fprintf(stderr, "dc connected=last_good\n");
            connected = true;
        }
        if (!connected)
            resolved_at = 0;
        sleep(3);
    }
    free(addresses);
    return NULL;
}

int dc_probe_start(void) {
    pthread_t thread;
    int rc = pthread_create(&thread, NULL, probe, NULL);
    if (rc) {
        errno = rc;
        return -1;
    }
    rc = pthread_detach(thread);
    if (rc) {
        errno = rc;
        return -1;
    }
    return 0;
}
