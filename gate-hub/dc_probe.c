#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

/* getaddrinfo does not return a DNS TTL. Match the lab resolver's five-second local TTL. */
enum { DC_TTL_SECONDS = 5, STALE_LIMIT_SECONDS = 30 };
static int resolve_dc(struct sockaddr_in *saved, char *ip, size_t ip_size) {
    struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    struct addrinfo *addresses = NULL;
    int rc = getaddrinfo("api.elsworne.example", "8080", &hints, &addresses);
    if (rc != 0) {
        fprintf(stderr, "dc DNS: %s\n", gai_strerror(rc));
        return -1;
    }
    *saved = *(struct sockaddr_in *)addresses->ai_addr;
    freeaddrinfo(addresses);
    if (!inet_ntop(AF_INET, &saved->sin_addr, ip, ip_size))
        return -1;
    fprintf(stderr, "dc resolved=%s ttl=%d\n", ip, DC_TTL_SECONDS);
    return 0;
}
static int connect_dc(const struct sockaddr_in *address) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    struct timeval timeout = {.tv_sec = 2};
    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout) != 0) {
        close(fd);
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
    struct sockaddr_in address = {0};
    char ip[INET_ADDRSTRLEN] = {0};
    time_t resolved_at = 0, last_good = 0;
    for (;;) {
        time_t now = time(NULL);
        if (now == (time_t)-1)
            return NULL;
        if (!resolved_at || now - resolved_at >= DC_TTL_SECONDS) {
            if (resolve_dc(&address, ip, sizeof ip) == 0) {
                resolved_at = now;
                last_good = now;
            } else if (!last_good || now - last_good > STALE_LIMIT_SECONDS) {
                fprintf(stderr, "ALERT dc DNS unavailable; stale address expired\n");
                resolved_at = 0;
                sleep(3);
                continue;
            } else {
                fprintf(stderr,
                        "ALERT dc DNS unavailable; using last good %s for at most %d seconds\n", ip,
                        STALE_LIMIT_SECONDS);
            }
        }
        if (connect_dc(&address) == 0) {
            fprintf(stderr, "dc connected=%s\n", ip);
        } else {
            fprintf(stderr, "dc connect_failed=%s errno=%d\n", ip, errno);
            resolved_at = 0;
        }
        sleep(3);
    }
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
