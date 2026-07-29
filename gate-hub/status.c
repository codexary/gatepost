#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static int write_full(int fd, const char *data, size_t length) {
    while (length) {
        ssize_t n = send(fd, data, length, 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        data += n;
        length -= (size_t)n;
    }
    return 0;
}
static int has_one_host(const char *request) {
    const char *line = strstr(request, "\r\n");
    if (!line)
        return 0;
    line += 2;
    int hosts = 0;
    while (line[0] != '\r' || line[1] != '\n') {
        const char *end = strstr(line, "\r\n");
        if (!end)
            return 0;
        if (end - line >= 5 && strncasecmp(line, "Host:", 5) == 0) {
            ++hosts;
            const char *value = line + 5;
            while (value < end && (*value == ' ' || *value == '\t'))
                ++value;
            if (value == end || hosts > 1)
                return 0;
            for (const char *p = value; p < end; ++p)
                if (*p <= ' ' || *p == ',')
                    return 0;
        }
        line = end + 2;
    }
    return hosts == 1;
}
static void serve_status(int fd) {
    char request[1024];
    size_t used = 0;
    while (used + 1 < sizeof request) {
        ssize_t n = recv(fd, request + used, sizeof request - used - 1, 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return;
        used += (size_t)n;
        request[used] = 0;
        if (strstr(request, "\r\n\r\n"))
            break;
    }
    if (!strstr(request, "\r\n\r\n"))
        return;
    const char *body, *status;
    if (!has_one_host(request)) {
        status = "400 Bad Request";
        body = "bad request\n";
    } else if (strncmp(request, "GET /status HTTP/1.1\r\n", 22) == 0) {
        status = "200 OK";
        body = "{\"status\":\"ok\"}\n";
    } else if (strncmp(request, "GET ", 4) == 0) {
        status = "404 Not Found";
        body = "not found\n";
    } else {
        status = "405 Method Not Allowed";
        body = "method not allowed\n";
    }
    char header[320], date[80];
    time_t now = time(NULL);
    struct tm utc;
    if (now == (time_t)-1 || !gmtime_r(&now, &utc) ||
        !strftime(date, sizeof date, "%a, %d %b %Y %H:%M:%S GMT", &utc))
        return;
    int n =
        snprintf(header, sizeof header,
                 "HTTP/1.1 %s\r\nDate: %s\r\nContent-Type: %s\r\nContent-Length: "
                 "%zu\r\nConnection: close\r\n\r\n",
                 status, date, strcmp(status, "200 OK") == 0 ? "application/json" : "text/plain",
                 strlen(body));
    if (n > 0 && (size_t)n < sizeof header && write_full(fd, header, (size_t)n) == 0)
        (void)write_full(fd, body, strlen(body));
}
static void *status_loop(void *unused) {
    (void)unused;
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0)
        return NULL;
    int reuse = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) != 0)
        return NULL;
    struct sockaddr_in address = {
        .sin_family = AF_INET, .sin_port = htons(8081), .sin_addr.s_addr = INADDR_ANY};
    if (bind(listener, (struct sockaddr *)&address, sizeof address) != 0 ||
        listen(listener, 16) != 0)
        return NULL;
    for (;;) {
        int fd = accept(listener, NULL, NULL);
        if (fd < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        serve_status(fd);
        if (close(fd) != 0)
            perror("status close");
    }
    if (close(listener) != 0)
        perror("status listener close");
    return NULL;
}
int status_start(void) {
    pthread_t thread;
    int rc = pthread_create(&thread, NULL, status_loop, NULL);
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
