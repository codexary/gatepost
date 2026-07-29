#define _POSIX_C_SOURCE 200809L
#include "sync.h"
#include <curl/curl.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
    FILE *file;
    const char *part_path;
    int resumed;
    int restart;
    char etag[100];
} transfer;
static size_t write_body(char *buffer, size_t size, size_t count, void *context) {
    transfer *state = context;
    return fwrite(buffer, size, count, state->file) * size;
}
static size_t read_header(char *buffer, size_t size, size_t count, void *context) {
    transfer *state = context;
    size_t length = size * count;
    if (state->resumed && length >= 12 && strncmp(buffer, "HTTP/1.1 200", 12) == 0) {
        if (fclose(state->file) != 0)
            return 0;
        state->file = fopen(state->part_path, "wb");
        if (!state->file)
            return 0;
        state->restart = 1;
        state->resumed = 0;
    }
    if (length > 6 && strncasecmp(buffer, "ETag:", 5) == 0) {
        const char *start = buffer + 5;
        while (start < buffer + length && (*start == ' ' || *start == '\t'))
            ++start;
        const char *end = start;
        while (end < buffer + length && *end != '\r' && *end != '\n')
            ++end;
        if ((size_t)(end - start) < sizeof state->etag) {
            memcpy(state->etag, start, (size_t)(end - start));
            state->etag[end - start] = 0;
        }
    }
    return length;
}
int hub_sync_once(const char *url, const char *output) {
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        return -1;
    CURL *curl = curl_easy_init();
    if (!curl) {
        curl_global_cleanup();
        return -1;
    }
    char part[512], etag_path[512], etag[100] = {0};
    if (snprintf(part, sizeof part, "%s.part", output) >= (int)sizeof part ||
        snprintf(etag_path, sizeof etag_path, "%s.etag", output) >= (int)sizeof etag_path) {
        curl_easy_cleanup(curl);
        curl_global_cleanup();
        return -1;
    }
    FILE *meta = fopen(etag_path, "r");
    if (meta) {
        (void)fgets(etag, sizeof etag, meta);
        fclose(meta);
        etag[strcspn(etag, "\r\n")] = 0;
    }
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, read_header);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_VERBOSE, getenv("GATEPOST_HTTP_VERBOSE") ? 1L : 0L);
    int result = -1;
    for (int attempt = 0; attempt < 5; ++attempt) {
        struct stat st;
        curl_off_t offset = stat(part, &st) == 0 ? st.st_size : 0;
        struct curl_slist *headers = NULL;
        char range[100], conditional[160];
        if (offset > 0) {
            /* The next byte starts at the current part-file length. */
            if (snprintf(range, sizeof range, "Range: bytes=%lld-", (long long)offset) < 0)
                break;
            headers = curl_slist_append(headers, range);
            if (etag[0]) {
                snprintf(conditional, sizeof conditional, "If-Range: %s", etag);
                headers = curl_slist_append(headers, conditional);
            }
        } else if (etag[0] && access(output, F_OK) == 0) {
            snprintf(conditional, sizeof conditional, "If-None-Match: %s", etag);
            headers = curl_slist_append(headers, conditional);
        }
        transfer state = {.part_path = part, .resumed = offset > 0};
        state.file = fopen(part, offset ? "ab" : "wb");
        if (!state.file) {
            curl_slist_free_all(headers);
            break;
        }
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &state);
        curl_easy_setopt(curl, CURLOPT_HEADERDATA, &state);
        CURLcode rc = curl_easy_perform(curl);
        long status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        int flush = state.file ? fclose(state.file) : -1;
        fprintf(stderr, "sync attempt=%d offset=%lld status=%ld curl=%d restart=%d\n", attempt + 1,
                (long long)offset, status, (int)rc, state.restart);
        curl_slist_free_all(headers);
        if (state.etag[0]) {
            strncpy(etag, state.etag, sizeof etag - 1);
            etag[sizeof etag - 1] = 0;
        }
        if (flush != 0)
            break;
        if (rc == CURLE_OK && status == 304) {
            unlink(part);
            result = 0;
            break;
        }
        if (rc == CURLE_OK && (status == 200 || status == 206)) {
            if (rename(part, output) != 0)
                break;
            meta = fopen(etag_path, "w");
            if (!meta)
                break;
            if (fprintf(meta, "%s\n", etag) < 0 || fclose(meta) != 0)
                break;
            result = 0;
            break;
        }
        sleep(2);
    }
    if (result == 0 && etag[0]) {
        char conditional[160];
        if (snprintf(conditional, sizeof conditional, "If-None-Match: %s", etag) > 0) {
            struct curl_slist *headers = curl_slist_append(NULL, conditional);
            FILE *sink = fopen("/dev/null", "wb");
            if (headers && sink) {
                transfer check = {.file = sink};
                curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
                curl_easy_setopt(curl, CURLOPT_WRITEDATA, &check);
                curl_easy_setopt(curl, CURLOPT_HEADERDATA, &check);
                CURLcode rc = curl_easy_perform(curl);
                long status = 0, new_connections = -1;
                curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
                curl_easy_getinfo(curl, CURLINFO_NUM_CONNECTS, &new_connections);
                fprintf(stderr, "sync conditional status=%ld curl=%d new_connections=%ld\n", status,
                        (int)rc, new_connections);
                if (rc != CURLE_OK || status != 304)
                    result = -1;
            }
            if (sink)
                fclose(sink);
            curl_slist_free_all(headers);
        }
    }
    curl_easy_cleanup(curl);
    curl_global_cleanup();
    return result;
}
static void *sync_loop(void *unused) {
    (void)unused;
    for (;;) {
        (void)hub_sync_once("http://api.elsworne.example:8080/tickets.gpb",
                            "/tmp/gatepost-tickets.gpb");
        sleep(20);
    }
    return NULL;
}
int hub_sync_start(void) {
    pthread_t thread;
    int rc = pthread_create(&thread, NULL, sync_loop, NULL);
    if (rc) {
        errno = rc;
        return -1;
    }
    return pthread_detach(thread) == 0 ? 0 : -1;
}
