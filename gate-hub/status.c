#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <openssl/evp.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const char *ticket_path;
static bool host_allowed(const char *value) {
    const char *names = getenv("GATEPOST_STATUS_HOSTS");
    if (!names || !*names)
        names = "hub.venue.lan,hub.venue.lan:8081,127.0.0.1:8081,localhost:8081";
    for (const char *start = names; *start;) {
        const char *end = strchr(start, ',');
        size_t length = end ? (size_t)(end - start) : strlen(start);
        if (strlen(value) == length && strncmp(value, start, length) == 0)
            return true;
        if (!end)
            break;
        start = end + 1;
    }
    return false;
}
static int write_full(int fd, const void *data, size_t length) {
    const char *cursor = data;
    while (length) {
        ssize_t count = send(fd, cursor, length, MSG_NOSIGNAL);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            return -1;
        cursor += count;
        length -= (size_t)count;
    }
    return 0;
}
static int send_reply(int fd, const char *status, const char *type, const char *extra,
                      const void *body, size_t length) {
    char header[512], date[80];
    time_t now = time(NULL);
    struct tm utc;
    if (now == (time_t)-1 || !gmtime_r(&now, &utc) ||
        !strftime(date, sizeof date, "%a, %d %b %Y %H:%M:%S GMT", &utc))
        return -1;
    int n = snprintf(header, sizeof header,
                     "HTTP/1.1 %s\r\nDate: %s\r\nContent-Type: %s\r\nContent-Length: "
                     "%zu\r\n%sConnection: close\r\n\r\n",
                     status, date, type, length, extra);
    return n > 0 && (size_t)n < sizeof header && write_full(fd, header, (size_t)n) == 0 &&
                   (!length || write_full(fd, body, length) == 0)
               ? 0
               : -1;
}
static int file_etag(FILE *file, char etag[68]) {
    EVP_MD_CTX *hash = EVP_MD_CTX_new();
    if (!hash || EVP_DigestInit_ex(hash, EVP_sha256(), NULL) != 1) {
        EVP_MD_CTX_free(hash);
        return -1;
    }
    char block[8192];
    size_t n;
    while ((n = fread(block, 1, sizeof block, file)) > 0)
        if (EVP_DigestUpdate(hash, block, n) != 1) {
            EVP_MD_CTX_free(hash);
            return -1;
        }
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned length = 0;
    int failed = ferror(file) || EVP_DigestFinal_ex(hash, digest, &length) != 1 || length != 32;
    EVP_MD_CTX_free(hash);
    if (failed || fseeko(file, 0, SEEK_SET) != 0)
        return -1;
    static const char digits[] = "0123456789abcdef";
    etag[0] = '"';
    for (size_t i = 0; i < 32; ++i) {
        etag[1 + i * 2] = digits[digest[i] >> 4];
        etag[2 + i * 2] = digits[digest[i] & 15];
    }
    etag[65] = '"';
    etag[66] = 0;
    return 0;
}
static void serve_tickets(int fd, const char *matching, const char *range) {
    FILE *file = fopen(ticket_path, "rb");
    if (!file) {
        (void)send_reply(fd, "503 Service Unavailable", "text/plain", "", "unavailable\n", 12);
        return;
    }
    struct stat st;
    char etag[68], extra[256];
    if (fstat(fileno(file), &st) != 0 || st.st_size < 0 || file_etag(file, etag) != 0) {
        fclose(file);
        return;
    }
    if (matching && strcmp(matching, etag) == 0) {
        snprintf(extra, sizeof extra, "ETag: %s\r\nAccept-Ranges: bytes\r\n", etag);
        (void)send_reply(fd, "304 Not Modified", "application/octet-stream", extra, NULL, 0);
        fclose(file);
        return;
    }
    off_t start = 0;
    if (range) {
        long long requested = -1;
        char tail;
        if (sscanf(range, "bytes=%lld-%c", &requested, &tail) != 1 || requested < 0) {
            (void)send_reply(fd, "400 Bad Request", "text/plain", "", "bad range\n", 10);
            fclose(file);
            return;
        }
        if (requested >= st.st_size) {
            snprintf(extra, sizeof extra, "Content-Range: bytes */%lld\r\n", (long long)st.st_size);
            (void)send_reply(fd, "416 Range Not Satisfiable", "text/plain", extra, NULL, 0);
            fclose(file);
            return;
        }
        start = (off_t)requested;
    }
    if (range)
        snprintf(extra, sizeof extra,
                 "ETag: %s\r\nAccept-Ranges: bytes\r\nContent-Range: bytes %lld-%lld/%lld\r\n",
                 etag, (long long)start, (long long)st.st_size - 1, (long long)st.st_size);
    else
        snprintf(extra, sizeof extra, "ETag: %s\r\nAccept-Ranges: bytes\r\n", etag);
    char header[512], date[80];
    time_t now = time(NULL);
    struct tm utc;
    if (now == (time_t)-1 || !gmtime_r(&now, &utc) ||
        !strftime(date, sizeof date, "%a, %d %b %Y %H:%M:%S GMT", &utc)) {
        fclose(file);
        return;
    }
    int n = snprintf(
        header, sizeof header,
        "HTTP/1.1 %s\r\nDate: %s\r\nContent-Type: application/octet-stream\r\nContent-Length: "
        "%lld\r\n%sConnection: close\r\n\r\n",
        range ? "206 Partial Content" : "200 OK", date, (long long)(st.st_size - start), extra);
    if (n <= 0 || (size_t)n >= sizeof header || write_full(fd, header, (size_t)n) != 0 ||
        fseeko(file, start, SEEK_SET) != 0) {
        fclose(file);
        return;
    }
    char block[8192];
    size_t count;
    while ((count = fread(block, 1, sizeof block, file)) > 0)
        if (write_full(fd, block, count) != 0)
            break;
    fclose(file);
}
static void serve_status(int fd) {
    char request[2048] = {0};
    size_t used = 0;
    while (used + 1 < sizeof request) {
        ssize_t n = recv(fd, request + used, sizeof request - used - 1, 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return;
        used += (size_t)n;
        if (strstr(request, "\r\n\r\n"))
            break;
    }
    if (!strstr(request, "\r\n\r\n"))
        return;
    char *line = strstr(request, "\r\n");
    if (!line)
        return;
    *line = 0;
    char *headers = line + 2;
    int hosts = 0;
    bool valid_host = false;
    char *matching = NULL, *range = NULL;
    for (char *p = headers; *p && !(p[0] == '\r' && p[1] == '\n');) {
        char *end = strstr(p, "\r\n");
        if (!end)
            return;
        *end = 0;
        if (strncasecmp(p, "Host:", 5) == 0) {
            char *value = p + 5;
            while (*value == ' ' || *value == '\t')
                ++value;
            ++hosts;
            valid_host = host_allowed(value);
        } else if (strncasecmp(p, "If-None-Match:", 14) == 0) {
            matching = p + 14;
            while (*matching == ' ')
                ++matching;
        } else if (strncasecmp(p, "Range:", 6) == 0) {
            range = p + 6;
            while (*range == ' ')
                ++range;
        }
        p = end + 2;
    }
    if (hosts != 1 || !valid_host)
        (void)send_reply(fd, "400 Bad Request", "text/plain", "", "bad request\n", 12);
    else if (strcmp(request, "GET /status HTTP/1.1") == 0)
        (void)send_reply(fd, "200 OK", "application/json", "", "{\"status\":\"ok\"}\n", 16);
    else if (strcmp(request, "GET /tickets HTTP/1.1") == 0)
        serve_tickets(fd, matching, range);
    else if (strncmp(request, "GET ", 4) == 0)
        (void)send_reply(fd, "404 Not Found", "text/plain", "", "not found\n", 10);
    else
        (void)send_reply(fd, "405 Method Not Allowed", "text/plain", "", "method not allowed\n",
                         19);
}
static void *status_loop(void *unused) {
    (void)unused;
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0)
        return NULL;
    int reuse = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) != 0) {
        close(listener);
        return NULL;
    }
    struct sockaddr_in address = {
        .sin_family = AF_INET, .sin_port = htons(8081), .sin_addr.s_addr = INADDR_ANY};
    if (bind(listener, (struct sockaddr *)&address, sizeof address) != 0 ||
        listen(listener, 16) != 0) {
        close(listener);
        return NULL;
    }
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
int status_start(const char *path) {
    ticket_path = path;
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
