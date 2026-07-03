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

static void *probe(void *unused) {
    (void)unused;
    struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    struct addrinfo *addresses = NULL;
    int rc;
    do {
        rc = getaddrinfo("api.elsworne.example", "8080", &hints, &addresses);
        if (rc != 0) {
            fprintf(stderr, "dc DNS: %s\n", gai_strerror(rc));
            sleep(1);
        }
    } while (rc != 0);
    struct sockaddr_in saved = *(struct sockaddr_in *)addresses->ai_addr;
    freeaddrinfo(addresses);
    char ip[INET_ADDRSTRLEN];
    if (!inet_ntop(AF_INET, &saved.sin_addr, ip, sizeof ip))
        return NULL;
    fprintf(stderr, "dc resolved=%s cache=forever\n", ip);
    for (;;) {
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0)
            return NULL;
        struct timeval timeout = {.tv_sec = 2};
        if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout) != 0) {
            perror("dc timeout");
            close(fd);
            return NULL;
        }
        if (connect(fd, (struct sockaddr *)&saved, sizeof saved) == 0)
            fprintf(stderr, "dc connected=%s\n", ip);
        else
            fprintf(stderr, "dc connect_failed=%s errno=%d\n", ip, errno);
        if (close(fd) != 0)
            perror("dc close");
        struct timespec pause = {.tv_sec = 3};
        while (nanosleep(&pause, &pause) != 0 && errno == EINTR) {
        }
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
