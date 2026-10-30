#define _POSIX_C_SOURCE 200809L
#include "sync.h"
#include "curl_failure_reason.h"
#include "durable.h"
#include "log.h"
#include "prometheus.h"
#include <curl/curl.h>
#include <errno.h>
#include <fcntl.h>
#include <openssl/evp.h>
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
    const char *etag_path;
    long long offset;
    int resumed;
    int restart;
    int range_ok;
    char etag[100];
} transfer;
/* Replace the ETag file whole: after a power loss it holds the old ETag or the new one. */
static int save_etag(const char *path, const char *etag) {
    char temporary[600];
    if (snprintf(temporary, sizeof temporary, "%s.tmpXXXXXX", path) >= (int)sizeof temporary)
        return -1;
    int fd = mkstemp(temporary);
    if (fd < 0)
        return -1;
    FILE *file = fdopen(fd, "w");
    if (!file) {
        (void)close(fd);
        (void)unlink(temporary);
        return -1;
    }
    int failed = fprintf(file, "%s\n", etag) < 0 || fflush(file) != 0 || fsync(fd) != 0;
    if (fclose(file) != 0)
        failed = 1;
    if (!failed && rename(temporary, path) != 0)
        failed = 1;
    if (failed) {
        (void)unlink(temporary);
        return -1;
    }
    return gate_sync_parent(path);
}
/* Flush a downloaded file to disk before it is renamed into place. */
static int sync_file(const char *path) {
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    int failed = fsync(fd) != 0;
    if (close(fd) != 0)
        failed = 1;
    return failed ? -1 : 0;
}
static int digest_matches(const char *path, const char *etag) {
    if (strlen(etag) != 66 || etag[0] != '"' || etag[65] != '"')
        return 0;
    FILE *file = fopen(path, "rb");
    if (!file)
        return 0;
    EVP_MD_CTX *sha = EVP_MD_CTX_new();
    if (!sha || EVP_DigestInit_ex(sha, EVP_sha256(), NULL) != 1) {
        fclose(file);
        EVP_MD_CTX_free(sha);
        return 0;
    }
    unsigned char block[8192], digest[EVP_MAX_MD_SIZE];
    size_t count;
    while ((count = fread(block, 1, sizeof block, file)) != 0)
        if (EVP_DigestUpdate(sha, block, count) != 1) {
            fclose(file);
            EVP_MD_CTX_free(sha);
            return 0;
        }
    int failed = ferror(file);
    if (fclose(file) != 0)
        failed = 1;
    unsigned digest_length = 0;
    if (EVP_DigestFinal_ex(sha, digest, &digest_length) != 1)
        failed = 1;
    EVP_MD_CTX_free(sha);
    if (failed)
        return 0;
    static const char hex[] = "0123456789abcdef";
    if (digest_length != 32)
        return 0;
    for (size_t i = 0; i < digest_length; ++i)
        if (etag[1 + i * 2] != hex[digest[i] >> 4] || etag[2 + i * 2] != hex[digest[i] & 15])
            return 0;
    return 1;
}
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
    if (state->resumed && length >= 14 && strncasecmp(buffer, "Content-Range:", 14) == 0) {
        long long start, end, total;
        if (sscanf(buffer + 14, " bytes %lld-%lld/%lld", &start, &end, &total) == 3 &&
            start == state->offset && end >= start && total > end)
            state->range_ok = 1;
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
            if (state->etag_path && save_etag(state->etag_path, state->etag) != 0)
                return 0;
        }
    }
    return length;
}
int hub_sync_tls_files_set(void) {
    return getenv("GATEPOST_TLS_CA") && getenv("GATEPOST_TLS_CERT") && getenv("GATEPOST_TLS_KEY");
}
const char *hub_dc_host(void) { return getenv("GATEPOST_DC_HOST"); }
int hub_sync_once(const char *url, const char *output, const char *connect_to,
                  hub_sync_failure *failure) {
    *failure = (hub_sync_failure){.curl_result = CURLE_FAILED_INIT};
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        return -1;
    CURL *curl = curl_easy_init();
    if (!curl) {
        curl_global_cleanup();
        return -1;
    }
    failure->local_reason = "install";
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
    struct curl_slist *connections = NULL;
    if (connect_to) {
        connections = curl_slist_append(NULL, connect_to);
        if (!connections || curl_easy_setopt(curl, CURLOPT_CONNECT_TO, connections) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_NOPROXY, "*") != CURLE_OK)
            goto configure_failed;
    }
    if (strncmp(url, "https://", 8) == 0 && hub_sync_tls_files_set()) {
        if (curl_easy_setopt(curl, CURLOPT_CAINFO, getenv("GATEPOST_TLS_CA")) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_CAPATH, NULL) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_SSLCERT, getenv("GATEPOST_TLS_CERT")) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_SSLKEY, getenv("GATEPOST_TLS_KEY")) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_3) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https") != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L) != CURLE_OK)
            goto configure_failed;
    }
    int result = -1;
    long last_status = -1;
    curl_off_t last_offset = -1;
    int last_curl = -1, last_restart = -1;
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
        } else if (etag[0] && digest_matches(output, etag)) {
            snprintf(conditional, sizeof conditional, "If-None-Match: %s", etag);
            headers = curl_slist_append(headers, conditional);
        }
        transfer state = {
            .part_path = part, .etag_path = etag_path, .offset = offset, .resumed = offset > 0};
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
        failure->curl_result = rc;
        failure->http_status = status;
        failure->local_reason = NULL;
        int flush = state.file ? fclose(state.file) : -1;
        if (getenv("GATEPOST_HTTP_VERBOSE") &&
            (status != last_status || offset != last_offset || (int)rc != last_curl ||
             state.restart != last_restart)) {
            gate_log("INFO", "dc_sync_attempt",
                     "attempt=%d offset=%lld status=%ld curl=%d restart=%d", attempt + 1,
                     (long long)offset, status, (int)rc, state.restart);
            last_status = status;
            last_offset = offset;
            last_curl = (int)rc;
            last_restart = state.restart;
        }
        curl_slist_free_all(headers);
        if (state.etag[0]) {
            strncpy(etag, state.etag, sizeof etag - 1);
            etag[sizeof etag - 1] = 0;
        }
        if (flush != 0) {
            failure->local_reason = "install";
            break;
        }
        if (rc == CURLE_OK && status == 304) {
            unlink(part);
            result = 0;
            break;
        }
        if (rc == CURLE_OK && (status == 200 || (status == 206 && state.range_ok)) &&
            digest_matches(part, etag)) {
            if (sync_file(part) != 0 || rename(part, output) != 0 ||
                gate_sync_parent(output) != 0) {
                failure->local_reason = "install";
                break;
            }
            result = 0;
            break;
        }
        if (rc == CURLE_OK && (status == 200 || status == 206))
            failure->local_reason = "install";
        if (rc == CURLE_OK && status == 206 && !state.range_ok)
            break;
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
                failure->curl_result = rc;
                failure->http_status = status;
                failure->local_reason = NULL;
                curl_easy_getinfo(curl, CURLINFO_NUM_CONNECTS, &new_connections);
                if (getenv("GATEPOST_HTTP_VERBOSE"))
                    gate_log("INFO", "dc_sync_conditional",
                             "status=%ld curl=%d new_connections=%ld", status, (int)rc,
                             new_connections);
                if (rc != CURLE_OK || status != 304) {
                    if (rc == CURLE_OK && status == 200)
                        failure->local_reason = "http";
                    result = -1;
                }
            }
            if (sink)
                fclose(sink);
            curl_slist_free_all(headers);
        }
    }
    curl_slist_free_all(connections);
    curl_easy_cleanup(curl);
    curl_global_cleanup();
    return result;
configure_failed:
    failure->local_reason = "tls_config";
    curl_slist_free_all(connections);
    curl_easy_cleanup(curl);
    curl_global_cleanup();
    return -1;
}
typedef struct {
    hub_sync_install install;
    void *context;
} sync_context;
static void *sync_loop(void *opaque) {
    sync_context settings = *(sync_context *)opaque;
    free(opaque);
    int last_result = -2;
    const char *last_reason = NULL;
    for (;;) {
        int tls = hub_sync_tls_files_set();
        const char *port = tls ? "8443" : "8080";
        const char *url = tls ? "https://api.elsworne.example:8443/season.txt"
                              : "http://api.elsworne.example:8080/season.txt";
        const char *output = "/tmp/gatepost-season.txt";
        const char *host = hub_dc_host();
        char connect_to[512];
        int length = host ? snprintf(connect_to, sizeof connect_to, "api.elsworne.example:%s:%s:%s",
                                     port, host, port)
                          : 0;
        hub_sync_failure failure = {.curl_result = CURLE_FAILED_INIT};
        int result = length < 0 || length >= (int)sizeof connect_to
                         ? -1
                         : hub_sync_once(url, output, host ? connect_to : NULL, &failure);
        const char *reason = result == 0            ? NULL
                             : failure.local_reason ? failure.local_reason
                                                    : gate_curl_failure_reason(failure.curl_result,
                                                                               failure.http_status);
        int installed = settings.install(result == 0, output, settings.context);
        prometheus_sync(installed);
        if (result != last_result ||
            (result != 0 && last_reason && strcmp(last_reason, reason) != 0)) {
            if (result == 0)
                gate_log("INFO", "dc_sync", "state=available");
            else
                gate_log("ERROR", "dc_sync", "state=failed reason=%s", reason);
            last_result = result;
            last_reason = reason;
        }
        sleep(20);
    }
    return NULL;
}
int hub_sync_start(hub_sync_install install, void *context) {
    sync_context *settings = malloc(sizeof *settings);
    if (!settings)
        return -1;
    *settings = (sync_context){install, context};
    pthread_t thread;
    int rc = pthread_create(&thread, NULL, sync_loop, settings);
    if (rc) {
        free(settings);
        errno = rc;
        return -1;
    }
    return pthread_detach(thread) == 0 ? 0 : -1;
}
