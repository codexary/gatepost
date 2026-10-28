#define _POSIX_C_SOURCE 200809L
#include "ticket_sync.h"
#include "../libgate/durable.h"
#include "../libgate/log.h"
#include "curl_failure_reason.h"
#include <curl/curl.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <openssl/evp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static char installed_hex[65];
static struct timespec confirmed_at;
static bool confirmed;

int gate_ticket_list_status(char hex[65], unsigned *confirmed_age) {
    memcpy(hex, installed_hex, sizeof installed_hex);
    if (!installed_hex[0])
        return 0;
    if (!confirmed)
        return 1;
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
        return 1;
    time_t seconds = now.tv_sec - confirmed_at.tv_sec;
    if (now.tv_nsec < confirmed_at.tv_nsec)
        --seconds;
    *confirmed_age = seconds > 0 ? (seconds > 31536000 ? 31536000 : (unsigned)seconds) : 0;
    return 2;
}

static void confirm_list(void) { confirmed = clock_gettime(CLOCK_MONOTONIC, &confirmed_at) == 0; }

typedef struct {
    FILE *file;
    char etag[100];
    char digest[65];
    bool status_line;
    bool headers_done;
    long long content_length;
    size_t received;
} fetch;
static size_t body_write(char *data, size_t size, size_t count, void *context) {
    fetch *state = context;
    state->received += size * count;
    return fwrite(data, size, count, state->file) * size;
}
static size_t header_read(char *data, size_t size, size_t count, void *context) {
    fetch *state = context;
    size_t length = size * count;
    const char *start = NULL;
    char *destination = NULL;
    size_t capacity = 0;
    if (length >= 5 && memcmp(data, "HTTP/", 5) == 0) {
        state->status_line = true;
        state->headers_done = false;
        state->content_length = -1;
        state->received = 0;
    } else if ((length == 2 && memcmp(data, "\r\n", 2) == 0) || (length == 1 && data[0] == '\n')) {
        state->headers_done = true;
    } else if (length >= 15 && strncasecmp(data, "Content-Length:", 15) == 0) {
        const char *digit = data + 15;
        const char *end = data + length;
        long long value = 0;
        bool valid = false;
        state->content_length = -1;
        while (digit < end && (*digit == ' ' || *digit == '\t'))
            ++digit;
        while (digit < end && *digit >= '0' && *digit <= '9') {
            int next = *digit - '0';
            if (value > (LLONG_MAX - next) / 10)
                return length;
            value = value * 10 + next;
            valid = true;
            ++digit;
        }
        while (digit < end && (*digit == ' ' || *digit == '\t'))
            ++digit;
        if (digit < end && *digit == '\r')
            ++digit;
        if (digit < end && *digit == '\n')
            ++digit;
        if (valid && digit == end)
            state->content_length = value;
    } else if (length > 6 && strncasecmp(data, "ETag:", 5) == 0) {
        start = data + 5;
        destination = state->etag;
        capacity = sizeof state->etag;
    } else if (length > 18 && strncasecmp(data, "X-Content-SHA256:", 17) == 0) {
        start = data + 17;
        destination = state->digest;
        capacity = sizeof state->digest;
    }
    if (start) {
        const char *end;
        while (start < data + length && (*start == ' ' || *start == '\t'))
            ++start;
        end = start;
        while (end < data + length && *end != '\r' && *end != '\n')
            ++end;
        if ((size_t)(end - start) < capacity) {
            memcpy(destination, start, (size_t)(end - start));
            destination[end - start] = 0;
        }
    }
    return length;
}
static int digest_matches(const char *path, const char *expected) {
    if (strlen(expected) != 64)
        return 0;
    FILE *source = fopen(path, "rb");
    EVP_MD_CTX *hash = EVP_MD_CTX_new();
    if (!source || !hash || EVP_DigestInit_ex(hash, EVP_sha256(), NULL) != 1) {
        if (source)
            fclose(source);
        EVP_MD_CTX_free(hash);
        return 0;
    }
    unsigned char block[8192], digest[EVP_MAX_MD_SIZE];
    size_t count;
    int failed = 0;
    while ((count = fread(block, 1, sizeof block, source)) != 0)
        if (EVP_DigestUpdate(hash, block, count) != 1) {
            failed = 1;
            break;
        }
    failed |= ferror(source) != 0;
    failed |= fclose(source) != 0;
    unsigned length = 0;
    failed |= EVP_DigestFinal_ex(hash, digest, &length) != 1 || length != 32;
    EVP_MD_CTX_free(hash);
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; !failed && i < 32; ++i)
        if (expected[i * 2] != hex[digest[i] >> 4] || expected[i * 2 + 1] != hex[digest[i] & 15])
            failed = 1;
    return !failed;
}
static long last_http_status;
static CURLcode last_curl_result;
static const char *last_failure_reason;
static const char *last_phase;
static size_t last_received;
static long long last_expected;

static int fetch_tickets(const char *url, const char *path, const gate_ticket_tls *tls) {
    char temporary[512], meta_path[512], meta_temp[512], backup[512], etag[100] = {0};
    if (snprintf(temporary, sizeof temporary, "%s.downloadXXXXXX", path) >= (int)sizeof temporary ||
        snprintf(meta_path, sizeof meta_path, "%s.etag", path) >= (int)sizeof meta_path ||
        snprintf(meta_temp, sizeof meta_temp, "%s.etag.tmpXXXXXX", path) >= (int)sizeof meta_temp ||
        snprintf(backup, sizeof backup, "%s.rollbackXXXXXX", path) >= (int)sizeof backup)
        return -1;
    FILE *meta = fopen(meta_path, "r");
    if (meta) {
        (void)fgets(etag, sizeof etag, meta);
        fclose(meta);
        etag[strcspn(etag, "\r\n")] = 0;
    }
    if (etag[0]) {
        char expected[65] = {0};
        int valid = strlen(etag) == 66 && etag[0] == '"' && etag[65] == '"';
        if (valid) {
            memcpy(expected, etag + 1, 64);
            valid = digest_matches(path, expected);
        }
        if (!valid) {
            gate_log("WARN", "ticket_etag", "state=dropped reason=list_mismatch");
            etag[0] = 0;
            if (unlink(meta_path) != 0 && errno != ENOENT)
                gate_log_errno("ticket_etag_unlink");
            installed_hex[0] = 0;
            confirmed = false;
        } else if (strcmp(installed_hex, expected) != 0) {
            memcpy(installed_hex, expected, sizeof installed_hex);
            confirmed = false;
        }
    } else {
        installed_hex[0] = 0;
        confirmed = false;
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
    /* Over TLS the body arrives in small records; write it to storage in large blocks.
       Fetches run one at a time in the main loop, so one static buffer is enough. */
    static char download_buffer[1024 * 1024];
    if (setvbuf(file, download_buffer, _IOFBF, sizeof download_buffer) != 0) {
        fclose(file);
        unlink(temporary);
        return -1;
    }
    CURL *curl = curl_easy_init();
    if (!curl) {
        fclose(file);
        unlink(temporary);
        return -1;
    }
    fetch state = {.file = file, .content_length = -1};
    struct curl_slist *headers = NULL;
    struct curl_slist *connect_to = NULL;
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
    if (tls && tls->files && strncasecmp(url, "https://", 8) == 0) {
        if (tls->connect_to) {
            connect_to = curl_slist_append(NULL, tls->connect_to);
            if (!connect_to || curl_easy_setopt(curl, CURLOPT_CONNECT_TO, connect_to) != CURLE_OK ||
                curl_easy_setopt(curl, CURLOPT_NOPROXY, "*") != CURLE_OK)
                goto tls_config_fail;
        }
        if (curl_easy_setopt(curl, CURLOPT_CAINFO, tls->files->ca) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_CAPATH, NULL) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_SSLCERT, tls->files->cert) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_SSLKEY, tls->files->key) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_3) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https") != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L) != CURLE_OK)
            goto tls_config_fail;
    }
    CURLcode result = curl_easy_perform(curl);
    long status = 0;
    if (curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status) != CURLE_OK)
        status = 0;
    last_http_status = status;
    last_curl_result = result;
    last_failure_reason = gate_curl_failure_reason(result, status);
    last_received = state.received;
    last_expected = state.content_length;
    if (result == CURLE_OK) {
        last_phase = "complete";
    } else {
        long connections = 0;
        if (curl_easy_getinfo(curl, CURLINFO_NUM_CONNECTS, &connections) == CURLE_OK &&
            connections == 0) {
            last_phase = "connect";
        } else if (!state.status_line) {
            curl_off_t appconnect_time = 0;
            if (strncasecmp(url, "https://", 8) == 0 &&
                curl_easy_getinfo(curl, CURLINFO_APPCONNECT_TIME_T, &appconnect_time) == CURLE_OK &&
                appconnect_time == 0)
                last_phase = "tls";
            else
                last_phase = "headers";
        } else {
            last_phase = state.headers_done ? "body" : "headers";
        }
    }
    if (result != CURLE_OK || (status != 200 && status != 304))
        goto fail;
    if (status == 304) {
        fclose(file);
        unlink(temporary);
        curl_slist_free_all(headers);
        curl_slist_free_all(connect_to);
        curl_easy_cleanup(curl);
        if (installed_hex[0])
            confirm_list();
        return 0;
    }
    if (!state.etag[0] || strlen(state.digest) != 64 || strlen(state.etag) != 66 ||
        state.etag[0] != '"' || state.etag[65] != '"' ||
        strncmp(state.etag + 1, state.digest, 64) != 0 || fflush(file) != 0 || fsync(fd) != 0)
        goto fail;
    if (fclose(file) != 0) {
        file = NULL;
        goto fail;
    }
    file = NULL;
    if (!digest_matches(temporary, state.digest))
        goto fail;
#ifdef GATEPOST_TEST_BUILD
    const char *fault = getenv("GATEPOST_TEST_META_WRITE_FAIL");
    if (fault && strcmp(fault, "1") == 0)
        goto fail;
#endif
    int meta_fd = mkstemp(meta_temp);
    if (meta_fd < 0)
        goto fail;
    meta = fdopen(meta_fd, "w");
    if (!meta) {
        close(meta_fd);
        unlink(meta_temp);
        goto fail;
    }
    int bad = fprintf(meta, "%s\n", state.etag) < 0 || fflush(meta) != 0 || fsync(meta_fd) != 0;
    if (fclose(meta) != 0)
        bad = 1;
    if (bad) {
        unlink(meta_temp);
        goto fail;
    }
    int had_old = access(path, F_OK) == 0;
    if (had_old) {
        int backup_fd = mkstemp(backup);
        if (backup_fd < 0) {
            unlink(meta_temp);
            goto fail;
        }
        close(backup_fd);
        unlink(backup);
        if (link(path, backup) != 0) {
            unlink(meta_temp);
            goto fail;
        }
    }
    if (rename(temporary, path) != 0) {
        unlink(backup);
        unlink(meta_temp);
        goto fail;
    }
    bool rename_fault = false;
#ifdef GATEPOST_TEST_BUILD
    fault = getenv("GATEPOST_TEST_META_RENAME_FAIL");
    rename_fault = fault && strcmp(fault, "1") == 0;
#endif
    if (rename_fault || rename(meta_temp, meta_path) != 0) {
        int restored = had_old ? rename(backup, path) : unlink(path);
        if (restored != 0)
            gate_log_errno("ticket_restore");
        unlink(backup);
        unlink(meta_temp);
        goto fail;
    }
    if (had_old)
        unlink(backup);
    /* If a power loss undoes either rename, the ETag check at the next start drops the ETag
       and the list is fetched again, so a failed sync is logged, not returned. */
    if (gate_sync_parent(path) != 0)
        gate_log_errno("ticket_directory_sync");
    curl_slist_free_all(headers);
    curl_slist_free_all(connect_to);
    curl_easy_cleanup(curl);
    memcpy(installed_hex, state.digest, sizeof installed_hex);
    confirm_list();
    return bad ? -1 : 1;
tls_config_fail:
    last_failure_reason = "tls_config";
fail:
    if (file)
        fclose(file);
    unlink(temporary);
    curl_slist_free_all(headers);
    curl_slist_free_all(connect_to);
    curl_easy_cleanup(curl);
    return -1;
}
int gate_fetch_tickets(const char *url, const char *path, const gate_ticket_tls *tls) {
    static bool failing;
    static const char *logged_failure_reason;
    static const char *logged_phase;
    last_http_status = 0;
    last_curl_result = CURLE_OK;
    last_failure_reason = "install";
    last_phase = "setup";
    last_received = 0;
    last_expected = -1;
    int result = fetch_tickets(url, path, tls);
    if (result < 0 && (!failing || !logged_failure_reason ||
                       strcmp(logged_failure_reason, last_failure_reason) != 0 ||
                       strcmp(logged_phase, last_phase) != 0)) {
        if (last_expected < 0)
            gate_log("WARN", "ticket_fetch",
                     "state=failed http=%ld curl=%d reason=%s phase=%s received=%zu "
                     "expected=unknown",
                     last_http_status, (int)last_curl_result, last_failure_reason, last_phase,
                     last_received);
        else
            gate_log("WARN", "ticket_fetch",
                     "state=failed http=%ld curl=%d reason=%s phase=%s received=%zu expected=%lld",
                     last_http_status, (int)last_curl_result, last_failure_reason, last_phase,
                     last_received, last_expected);
    } else if (result >= 0 && failing)
        gate_log("INFO", "ticket_fetch", "state=recovered");
    failing = result < 0;
    logged_failure_reason = failing ? last_failure_reason : NULL;
    logged_phase = failing ? last_phase : NULL;
    return result;
}
