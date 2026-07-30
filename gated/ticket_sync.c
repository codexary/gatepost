#define _POSIX_C_SOURCE 200809L
#include "ticket_sync.h"
#include <curl/curl.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
    FILE *file;
    char etag[100];
} fetch;
static size_t body_write(char *data, size_t size, size_t count, void *context) {
    fetch *state = context;
    return fwrite(data, size, count, state->file) * size;
}
static size_t header_read(char *data, size_t size, size_t count, void *context) {
    fetch *state = context;
    size_t length = size * count;
    if (length > 6 && strncasecmp(data, "ETag:", 5) == 0) {
        const char *start = data + 5, *end;
        while (start < data + length && (*start == ' ' || *start == '\t'))
            ++start;
        end = start;
        while (end < data + length && *end != '\r' && *end != '\n')
            ++end;
        if ((size_t)(end - start) < sizeof state->etag) {
            memcpy(state->etag, start, (size_t)(end - start));
            state->etag[end - start] = 0;
        }
    }
    return length;
}
int gate_fetch_tickets(const char *url, const char *path) {
    char temporary[512], meta_path[512], etag[100] = {0};
    if (snprintf(temporary, sizeof temporary, "%s.downloadXXXXXX", path) >= (int)sizeof temporary ||
        snprintf(meta_path, sizeof meta_path, "%s.etag", path) >= (int)sizeof meta_path)
        return -1;
    FILE *meta = fopen(meta_path, "r");
    if (meta) {
        (void)fgets(etag, sizeof etag, meta);
        fclose(meta);
        etag[strcspn(etag, "\r\n")] = 0;
    }
    int fd = mkstemp(temporary);
    if (fd < 0)
        return -1;
    FILE *file = fdopen(fd, "wb");
    if (!file) {
        close(fd);
        unlink(temporary);
        return -1;
    }
    CURL *curl = curl_easy_init();
    if (!curl) {
        fclose(file);
        unlink(temporary);
        return -1;
    }
    fetch state = {.file = file};
    struct curl_slist *headers = NULL;
    char conditional[160];
    if (etag[0] && access(path, F_OK) == 0) {
        if (snprintf(conditional, sizeof conditional, "If-None-Match: %s", etag) >=
            (int)sizeof conditional)
            goto fail;
        headers = curl_slist_append(NULL, conditional);
        if (!headers)
            goto fail;
    }
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, body_write);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &state);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_read);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &state);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 300L);
    CURLcode result = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    if (result != CURLE_OK || (status != 200 && status != 304))
        goto fail;
    if (status == 304) {
        fclose(file);
        unlink(temporary);
        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);
        return 0;
    }
    if (!state.etag[0] || fflush(file) != 0 || fsync(fd) != 0)
        goto fail;
    if (fclose(file) != 0) {
        file = NULL;
        goto fail;
    }
    file = NULL;
    if (rename(temporary, path) != 0)
        goto fail;
    meta = fopen(meta_path, "w");
    if (!meta)
        goto fail;
    int bad =
        fprintf(meta, "%s\n", state.etag) < 0 || fflush(meta) != 0 || fsync(fileno(meta)) != 0;
    if (fclose(meta) != 0)
        bad = 1;
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return bad ? -1 : 1;
fail:
    if (file)
        fclose(file);
    unlink(temporary);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return -1;
}
