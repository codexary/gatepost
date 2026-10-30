#define _POSIX_C_SOURCE 200809L
#include "admission.h"
#include "alert.h"
#include "log.h"
#include "metrics.h"
#include "prometheus.h"
#include "protocol_io.h"
#include "report.h"
#include "reports.h"
#include "season.h"
#include "security.h"
#include "sync.h"
#include "ticket_signature.h"
#include "tickets.h"
#include "tls.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

/* SCAN, gate ID and barcode, with room to read LF and append NUL. */
enum { LINE_SIZE = 5 + 63 + 1 + GATE_BARCODE_MAX + 2, QUEUE_SIZE = 64, WORKERS = 8 };
typedef struct {
    int fd;
    struct sockaddr_in address;
} accepted_client;
typedef struct {
    accepted_client sockets[QUEUE_SIZE];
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
    report_store reports;
    const char *mac_directory;
    SSL_CTX *tls_context;
    queue work;
} hub;
static long long timestamp_us(clockid_t clock);
static int read_list(const char *path, unsigned char **bytes, size_t *length) {
    FILE *file = fopen(path, "rb");
    if (!file)
        return -1;
    struct stat st;
    if (fstat(fileno(file), &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 0 ||
        (uintmax_t)st.st_size > SIZE_MAX - 1) {
        fclose(file);
        errno = EINVAL;
        return -1;
    }
    *length = (size_t)st.st_size;
    *bytes = malloc(*length + 1);
    if (!*bytes) {
        fclose(file);
        return -1;
    }
    size_t received = fread(*bytes, 1, *length, file);
    int extra = fgetc(file);
    int failed = received != *length || extra != EOF || ferror(file);
    if (fclose(file) != 0)
        failed = 1;
    if (failed) {
        free(*bytes);
        *bytes = NULL;
        errno = EAGAIN;
        return -1;
    }
    (*bytes)[*length] = 0;
    return 0;
}
static void free_admissions(admission *entries, size_t count) {
    for (size_t i = 0; i < count; ++i)
        admission_destroy(&entries[i]);
    free(entries);
}
#ifdef GATEPOST_TEST_BUILD
/* Test builds only: hold a season switch between the report copy and store_lock until the
   file named by GATEPOST_TEST_SEASON_HOLD exists (at most 10 s), so a test can record a
   report in between. */
static void season_test_hold(void) {
    const char *release = getenv("GATEPOST_TEST_SEASON_HOLD");
    if (!release)
        return;
    gate_log("INFO", "season_list", "state=test_hold");
    for (int i = 0; i < 1000 && access(release, F_OK) != 0; ++i) {
        struct timespec pause = {.tv_nsec = 10L * 1000 * 1000};
        while (nanosleep(&pause, &pause) < 0 && errno == EINTR) {
        }
    }
}
#endif
static int season_install(int download_ok, const char *path, void *context) {
    if (!download_ok)
        return 0;
    hub *owner = context;
    long long started = timestamp_us(CLOCK_MONOTONIC);
    unsigned char *bytes = NULL;
    size_t length = 0;
    season_snapshot *next = NULL;
    gate_store store = {0};
    admission *entries = NULL;
    size_t initialized = 0;
    char(*report_barcodes)[GATE_BARCODE_MAX + 1] = NULL;
    size_t report_count = 0;
    char etag_path[512], confirmed[100] = {0};
    const char *reason = "digest";
    int saved_errno = 0;
    if (snprintf(etag_path, sizeof etag_path, "%s.etag", path) >= (int)sizeof etag_path)
        goto rejected;
    FILE *meta = fopen(etag_path, "r");
    if (!meta)
        goto rejected;
    int got_etag = fgets(confirmed, sizeof confirmed, meta) != NULL;
    fclose(meta);
    if (!got_etag)
        goto rejected;
    confirmed[strcspn(confirmed, "\r\n")] = 0;
    season_snapshot *current = season_snapshot_acquire();
    int already_current = current && strcmp(current->etag, confirmed) == 0;
    season_snapshot_release(current);
    if (already_current)
        return 1;
    if (read_list(path, &bytes, &length) != 0)
        goto rejected;
    next = season_snapshot_new(bytes, length);
    if (!next)
        goto rejected;
    bytes = NULL;
    if (strcmp(next->etag, confirmed) != 0)
        goto rejected;
    reason = "load";
    if (gate_store_load_bytes(&store, (const char *)next->bytes, next->length) != 0) {
        saved_errno = errno;
        goto rejected;
    }
    /* A downloaded list with no ticket is refused; the start file keeps its own rules. */
    if (!store.count) {
        saved_errno = EINVAL;
        goto rejected;
    }
    entries = calloc(store.count, sizeof *entries);
    if (!entries) {
        saved_errno = errno;
        goto rejected;
    }
    for (size_t i = 0; i < store.count; ++i) {
        if (admission_init(&entries[i], owner->admission_mode) != 0) {
            saved_errno = EINVAL;
            goto rejected;
        }
        ++initialized;
    }
    if (reports_barcodes_copy(&owner->reports, &report_barcodes, &report_count) != 0) {
        saved_errno = errno;
        goto rejected;
    }
#ifdef GATEPOST_TEST_BUILD
    season_test_hold();
#endif
    int lock_error = pthread_mutex_lock(&owner->metrics.store_lock);
    if (lock_error) {
        saved_errno = lock_error;
        goto rejected;
    }
    lock_error = pthread_mutex_lock(&owner->metrics.stats_lock);
    if (lock_error) {
        pthread_mutex_unlock(&owner->metrics.store_lock);
        saved_errno = lock_error;
        goto rejected;
    }
    size_t used = 0;
    for (size_t i = 0; i < store.count; ++i) {
        gate_ticket *old = gate_store_find(&owner->store, store.items[i].barcode);
        if (old && atomic_load(&owner->entries[old - owner->store.items].entered))
            atomic_store(&entries[i].entered, true);
    }
    /* A report recorded after the copy marks its old entry, which is carried above by
       barcode; if its ticket is only in this list, the second copy after the switch
       marks it. */
    for (size_t i = 0; i < report_count; ++i) {
        gate_ticket *ticket = gate_store_find(&store, report_barcodes[i]);
        if (ticket)
            atomic_store(&entries[ticket - store.items].entered, true);
    }
    for (size_t i = 0; i < store.count; ++i)
        used += atomic_load(&entries[i].entered);
    gate_store old_store = owner->store;
    admission *old_entries = owner->entries;
    size_t old_count = owner->initialized;
    owner->store = store;
    owner->entries = entries;
    owner->initialized = initialized;
    season_snapshot *old_snapshot = season_snapshot_swap(next);
    owner->metrics.tickets = (unsigned)store.count;
    pthread_mutex_unlock(&owner->metrics.stats_lock);
    pthread_mutex_unlock(&owner->metrics.store_lock);
    free(report_barcodes);
    report_barcodes = NULL;
    report_count = 0;
    free_admissions(old_entries, old_count);
    gate_store_free(&old_store);
    season_snapshot_release(old_snapshot);
    size_t late = 0;
    int report_marks_error = 0;
    /* Reports recorded between the first copy and the switch whose ticket was not in the
       old list marked nothing; copy again and mark them here. A report recorded after
       this copy marks the new entry itself. */
    if (reports_barcodes_copy(&owner->reports, &report_barcodes, &report_count) != 0) {
        report_marks_error = errno;
    } else {
        lock_error = pthread_mutex_lock(&owner->metrics.store_lock);
        if (lock_error) {
            report_marks_error = lock_error;
        } else {
            for (size_t i = 0; i < report_count; ++i) {
                gate_ticket *ticket = gate_store_find(&owner->store, report_barcodes[i]);
                if (ticket && admission_scan(&owner->entries[ticket - owner->store.items]) ==
                                  ADMISSION_ACCEPT)
                    ++late;
            }
            pthread_mutex_unlock(&owner->metrics.store_lock);
        }
    }
    free(report_barcodes);
    used += late;
    gate_log("INFO", "season_list", "state=installed tickets=%zu used=%zu load_ms=%lld",
             store.count, used, (timestamp_us(CLOCK_MONOTONIC) - started) / 1000);
    if (report_marks_error)
        gate_log("ERROR", "season_list", "state=report_marks_incomplete errno=%d",
                 report_marks_error);
    return 1;
rejected:
    if (!saved_errno)
        saved_errno = errno ? errno : EINVAL;
    static char last_etag[100];
    static char last_reason[16];
    if (strcmp(last_etag, confirmed) != 0 || strcmp(last_reason, reason) != 0) {
        if (strcmp(reason, "load") == 0)
            gate_log("ERROR", "season_list", "state=rejected reason=load errno=%d", saved_errno);
        else
            gate_log("ERROR", "season_list", "state=rejected reason=digest");
        snprintf(last_etag, sizeof last_etag, "%s", confirmed);
        snprintf(last_reason, sizeof last_reason, "%s", reason);
    }
    free(bytes);
    free(report_barcodes);
    season_snapshot_release(next);
    free_admissions(entries, initialized);
    gate_store_free(&store);
    return 0;
}
typedef struct {
    hub *owner;
    accepted_client accepted;
} client;

static long long timestamp_us(clockid_t clock) {
    struct timespec value;
    if (clock_gettime(clock, &value) != 0)
        return 0;
    return (long long)value.tv_sec * 1000000 + value.tv_nsec / 1000;
}

/* A diagnostic view may name untrusted bytes; only the format helpers log them. */
typedef struct {
    char gate[64];
    const char *barcode;
    size_t length;
} request_diagnostic;

static const char *log_gate(const char *gate) {
    return gate_ticket_field_length(gate) ? gate : "unknown";
}

static void diagnostic_gate(request_diagnostic *diagnostic, const char *gate, size_t length) {
    if (!length || length >= sizeof diagnostic->gate)
        return;
    char field[64];
    memcpy(field, gate, length);
    field[length] = 0;
    if (gate_ticket_field_length(field) == length)
        memcpy(diagnostic->gate, field, length + 1);
}

static const char *refusal_name(hub_refusal reason) {
    switch (reason) {
    case HUB_MAC_MISSING:
        return "mac_missing";
    case HUB_UNKNOWN_GATE:
        return "unknown_gate";
    case HUB_MAC_INVALID:
        return "mac_invalid";
    case HUB_INVALID_BARCODE:
        return "invalid_barcode";
    case HUB_REPORT_CONFLICT:
        return "report_conflict";
    case HUB_STORAGE_FAILED:
        return "storage_failed";
    case HUB_INVALID_REPORT:
        return "invalid_report";
    case HUB_GATE_MISMATCH:
        return "gate_mismatch";
    case HUB_MAC_REQUIRED:
        return "mac_required";
    case HUB_REQUEST_OK:
        break;
    }
    return "unknown";
}

static void log_refusal(const char *event, const request_diagnostic *diagnostic, hub_refusal reason,
                        long long started) {
    char field[80];
    gate_ticket_log_field(field, sizeof field, diagnostic->barcode, diagnostic->length);
    gate_log(reason == HUB_STORAGE_FAILED ? "ERROR" : "WARN", event,
             "gate=%s %s result=ERROR reason=%s decision_us=%lld", log_gate(diagnostic->gate),
             field, refusal_name(reason), timestamp_us(CLOCK_MONOTONIC) - started);
}

static void log_connection(const char *event, const char *gate, const char *peer) {
    flockfile(stderr);
    (void)fprintf(stderr, "time=%lld level=INFO event=%s gate=%s peer=%s\n",
                  timestamp_us(CLOCK_REALTIME), event, log_gate(gate), peer);
    funlockfile(stderr);
}

static void log_scan(const char *gate, const char *ticket, const char *result, long long started) {
    char field[80];
    gate_ticket_log_field(field, sizeof field, ticket, strlen(ticket));
    gate_log("INFO", "scan", "gate=%s %s result=%s decision_us=%lld", log_gate(gate), field, result,
             timestamp_us(CLOCK_MONOTONIC) - started);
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

static void peer_name(const struct sockaddr_in *address, char *peer, size_t capacity) {
    char host[INET_ADDRSTRLEN];
    (void)inet_ntop(AF_INET, &address->sin_addr, host, sizeof host);
    (void)snprintf(peer, capacity, "%s:%u", host, ntohs(address->sin_port));
}

static void serve_line(hub *owner, int fd, const struct sockaddr_in *address) {
    char line[LINE_SIZE] = {0};
    char gate[64] = "unknown";
    char peer[INET_ADDRSTRLEN + 8];
    peer_name(address, peer, sizeof peer);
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
            request_diagnostic diagnostic = {
                .gate = "unknown", .barcode = ticket, .length = strlen(ticket)};
            char *space = strchr(ticket, ' ');
            if (space) {
                *space = '\0';
                diagnostic_gate(&diagnostic, ticket, strlen(ticket));
                diagnostic.barcode = space + 1;
                diagnostic.length = strlen(space + 1);
                if (!*ticket || strlen(ticket) >= sizeof gate) {
                    if (owner->mac_directory)
                        log_refusal("scan", &diagnostic, HUB_MAC_REQUIRED, started);
                    break;
                }
                prometheus_connection(gate, -1);
                memcpy(gate, ticket, strlen(ticket) + 1);
                prometheus_connection(gate, 1);
                ticket = space + 1;
            }
            if (!*ticket || strlen(ticket) > GATE_BARCODE_MAX) {
                if (owner->mac_directory)
                    log_refusal("scan", &diagnostic, HUB_MAC_REQUIRED, started);
                else
                    log_scan(gate, ticket, "ERROR", started);
                prometheus_scan(gate, "error",
                                (double)(timestamp_us(CLOCK_MONOTONIC) - started) / 1000000.0);
                break;
            }
            if (owner->mac_directory) {
                log_refusal("scan", &diagnostic, HUB_MAC_REQUIRED, started);
                prometheus_scan(gate, "error",
                                (double)(timestamp_us(CLOCK_MONOTONIC) - started) / 1000000.0);
                if (send_all(fd, "ERROR\n") != 0)
                    break;
                continue;
            }
            if (pthread_mutex_lock(&owner->metrics.store_lock) != 0)
                break;
            gate_ticket *found = gate_store_find(&owner->store, ticket);
            bool known = found != NULL;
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
                            : !known                       ? "reject_unknown"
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
                (void)prometheus_gate_list(gate, NULL, 0, 0, 1);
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

typedef struct {
    uint32_t id;
    uint8_t type;
    uint16_t length;
    unsigned char payload[GATE_WIRE_MAX];
    gate_message reply;
    bool valid;
} cached_reply;

static void reply_text(gate_message *reply, uint8_t type, const char *text) {
    reply->type = type;
    reply->length = (uint16_t)strlen(text);
    memcpy(reply->payload, text, reply->length);
}

/* CONFIG is text but its frame payload is not NUL terminated. */
static int parse_gate_list(const gate_message *request, char hex[65], int *has_age, unsigned *age) {
    const unsigned char *payload = request->payload;
    size_t length = request->length;
    *has_age = 0;
    *age = 0;
    if (length < 9 || memcmp(payload, "list=", 5) != 0)
        return 0;
    if (length == 9 && memcmp(payload + 5, "none", 4) == 0) {
        memcpy(hex, "none", 5);
        return 1;
    }
    if (length < 69)
        return 0;
    for (size_t i = 5; i < 69; ++i)
        if (!((payload[i] >= '0' && payload[i] <= '9') || (payload[i] >= 'a' && payload[i] <= 'f')))
            return 0;
    memcpy(hex, payload + 5, 64);
    hex[64] = 0;
    if (length == 69)
        return 1;
    static const char suffix[] = " confirmed_age=";
    if (length <= 69 + sizeof suffix - 1 || memcmp(payload + 69, suffix, sizeof suffix - 1) != 0)
        return 0;
    unsigned value = 0;
    for (size_t i = 69 + sizeof suffix - 1; i < length; ++i) {
        if (payload[i] < '0' || payload[i] > '9')
            return 0;
        unsigned digit = (unsigned)(payload[i] - '0');
        if (value > (31536000U - digit) / 10)
            return 0;
        value = value * 10 + digit;
    }
    *has_age = 1;
    *age = value;
    return 1;
}

static int lowercase_hex(const char *text, size_t length) {
    if (strlen(text) != length)
        return 0;
    for (size_t i = 0; i < length; ++i)
        if (!((text[i] >= '0' && text[i] <= '9') || (text[i] >= 'a' && text[i] <= 'f')))
            return 0;
    return 1;
}

static hub_refusal verify_scan_mac(const hub *owner, const char *gate_id, uint64_t sequence,
                                   const char *barcode, const char *hex) {
    unsigned char key[crypto_auth_hmacsha256_KEYBYTES];
    unsigned char expected[crypto_auth_hmacsha256_BYTES], received[crypto_auth_hmacsha256_BYTES];
    if (!*hex)
        return HUB_MAC_MISSING;
    if (!lowercase_hex(hex, 64))
        return HUB_MAC_INVALID;
    hub_refusal reason = HUB_REQUEST_OK;
    if (gate_mac_key_load(owner->mac_directory, "hub", gate_id, key) != 0)
        reason = HUB_UNKNOWN_GATE;
    else if (gate_scan_mac(gate_id, sequence, barcode, key, expected) != 0 ||
             sodium_hex2bin(received, sizeof received, hex, 64, NULL, NULL, NULL) != 0 ||
             sodium_memcmp(expected, received, sizeof expected) != 0)
        reason = HUB_MAC_INVALID;
    sodium_memzero(key, sizeof key);
    sodium_memzero(expected, sizeof expected);
    sodium_memzero(received, sizeof received);
    return reason;
}

static hub_refusal scan_barcode(const hub *owner, const gate_message *request,
                                char barcode[GATE_BARCODE_MAX + 1],
                                request_diagnostic *diagnostic) {
    if (!owner->mac_directory || request->type == GATE_LOOKUP) {
        if (!request->length || request->length > GATE_BARCODE_MAX ||
            memchr(request->payload, 0, request->length))
            return HUB_INVALID_BARCODE;
        memcpy(barcode, request->payload, request->length);
        barcode[request->length] = 0;
        return HUB_REQUEST_OK;
    }
    char text[GATE_WIRE_MAX + 1];
    memcpy(text, request->payload, request->length);
    text[request->length] = 0;
    gate_ticket_fields parsed;
    if (gate_ticket_parse(text, request->length, &parsed) == 0)
        return HUB_MAC_MISSING; /* A bare signed barcode has no claimed gate. */
    char *sequence_text = strchr(text, '|');
    if (!sequence_text)
        return HUB_MAC_MISSING;
    *sequence_text++ = 0;
    char *hex = strchr(sequence_text, '|');
    if (!hex)
        return HUB_MAC_MISSING;
    diagnostic_gate(diagnostic, text, strlen(text));
    *hex++ = 0;
    /* A bare signed barcode in the MAC slot is a missing envelope field. */
    if (strncmp(hex, "GP1|", 4) == 0) {
        diagnostic->barcode = (const char *)request->payload + (hex - text);
        diagnostic->length = request->length - (size_t)(hex - text);
        return HUB_MAC_MISSING;
    }
    char *ticket = strchr(hex, '|');
    if (!ticket)
        return HUB_MAC_MISSING;
    *ticket++ = 0;
    diagnostic->barcode = (const char *)request->payload + (ticket - text);
    diagnostic->length = request->length - (size_t)(ticket - text);
    if (!*hex || !gate_ticket_field_length(text))
        return HUB_MAC_MISSING;
    uint64_t sequence = 0;
    if (*sequence_text < '1' || *sequence_text > '9')
        return HUB_MAC_MISSING;
    for (const char *p = sequence_text; *p; ++p) {
        if (*p < '0' || *p > '9' || sequence > (UINT64_MAX - (unsigned)(*p - '0')) / 10)
            return HUB_MAC_MISSING;
        sequence = sequence * 10 + (unsigned)(*p - '0');
    }
    if (!diagnostic->length || diagnostic->length > GATE_BARCODE_MAX ||
        memchr(ticket, 0, diagnostic->length))
        return HUB_INVALID_BARCODE;
    hub_refusal reason = verify_scan_mac(owner, text, sequence, ticket, hex);
    if (reason != HUB_REQUEST_OK)
        return reason;
    strcpy(barcode, ticket);
    return HUB_REQUEST_OK;
}

static hub_refusal report_fields(const hub *owner, const gate_message *request, char id[33],
                                 char gate_id[64], char barcode[GATE_BARCODE_MAX + 1],
                                 request_diagnostic *diagnostic) {
    char text[GATE_WIRE_MAX + 1];
    memcpy(text, request->payload, request->length);
    text[request->length] = 0;
    /* Read whole tokens for diagnostics; scanf widths must not truncate a gate claim. */
    const char *space = " \t\r\n\v\f";
    const char *token = text + strspn(text, space);
    token += strcspn(token, space);
    token += strspn(token, space);
    size_t gate_length = strcspn(token, space);
    diagnostic_gate(diagnostic, token, gate_length);
    token += gate_length;
    token += strspn(token, space);
    if (*token) {
        diagnostic->barcode = (const char *)request->payload + (token - text);
        diagnostic->length = strcspn(token, space);
    }
    size_t limit = owner->mac_directory ? GATE_REPORT_LINE_SIZE - 1 : GATE_REPORT_STORED_LINE_SIZE;
    if (!request->length || request->length >= limit ||
        memchr(request->payload, 0, request->length))
        return HUB_INVALID_REPORT;
    char extra;
    if (!owner->mac_directory)
        return sscanf(text, GATE_REPORT_FIELDS, id, gate_id, barcode, &extra) == 3
                   ? HUB_REQUEST_OK
                   : HUB_INVALID_REPORT;
    char hex[65];
    int id_end = 0, gate_end = 0, barcode_end = 0;
    int count =
        sscanf(text, "%32s%n %63s%n %" GATE_REPORT_STRINGIFY(GATE_BARCODE_MAX) "s%n %64s %c", id,
               &id_end, gate_id, &gate_end, barcode, &barcode_end, hex, &extra);
    if (count < 3 || count > 4 || !isspace((unsigned char)text[id_end]) ||
        !isspace((unsigned char)text[gate_end]) ||
        (text[barcode_end] && !isspace((unsigned char)text[barcode_end])) ||
        !lowercase_hex(id, 32) || !gate_ticket_field_length(gate_id))
        return HUB_INVALID_REPORT;
    if (count == 3)
        return HUB_MAC_MISSING;
    return reports_verify_mac(owner->mac_directory, id, gate_id, barcode, hex);
}

/* Inspect identity before reply caching or MAC verification. The diagnostic keeps
   only the barcode slice, never the MAC envelope, for gate_ticket_log_field. */
static int tls_gate_matches(const gate_message *request, const char *peer_gate,
                            request_diagnostic *diagnostic) {
    const char *payload = (const char *)request->payload;
    const char *claim = NULL;
    size_t claim_length = 0;
    if (request->type == GATE_SCAN) {
        gate_ticket_fields parsed;
        if (gate_ticket_parse(payload, request->length, &parsed) == 0)
            return 1; /* A bare signed barcode makes no gate claim. */
        const char *end = payload + request->length;
        const char *separator = memchr(payload, '|', request->length);
        if (!separator)
            return 1;
        claim = payload;
        claim_length = (size_t)(separator - payload);
        for (int i = 0; i < 2; ++i) {
            ++separator;
            separator = memchr(separator, '|', (size_t)(end - separator));
            if (!separator)
                return 1; /* No complete MAC envelope. */
        }
        diagnostic->barcode = separator + 1;
        diagnostic->length = (size_t)(end - diagnostic->barcode);
    } else if (request->type == GATE_REPORT) {
        size_t offset = 0;
        while (offset < request->length && isspace((unsigned char)payload[offset]))
            ++offset;
        while (offset < request->length && !isspace((unsigned char)payload[offset]))
            ++offset;
        while (offset < request->length && isspace((unsigned char)payload[offset]))
            ++offset;
        claim = payload + offset;
        while (offset < request->length && !isspace((unsigned char)payload[offset]))
            ++offset;
        claim_length = (size_t)(payload + offset - claim);
        if (!claim_length)
            return 1;
        while (offset < request->length && isspace((unsigned char)payload[offset]))
            ++offset;
        diagnostic->barcode = payload + offset;
        while (offset < request->length && !isspace((unsigned char)payload[offset]))
            ++offset;
        diagnostic->length = (size_t)(payload + offset - diagnostic->barcode);
    } else
        return 1;
    return claim_length == strlen(peer_gate) && memcmp(claim, peer_gate, claim_length) == 0;
}

static bool hello_matches_peer(const gate_message *request, const char *peer_gate) {
    return request->length == strlen(peer_gate) &&
           memcmp(request->payload, peer_gate, request->length) == 0;
}

static void serve_binary(hub *owner, int fd, SSL *tls, const char *peer_gate,
                         const struct sockaddr_in *address) {
    gate_frame_reader reader = {0};
    cached_reply cache[8] = {0};
    size_t next_cache = 0;
    gate_message request, reply;
    char gate[64] = "unknown";
    bool gate_identified = false;
    char peer[INET_ADDRSTRLEN + 8];
    peer_name(address, peer, sizeof peer);
    log_connection("connection_open", gate, peer);
    prometheus_connection(gate, 1);
    bool identity_checked = peer_gate == NULL;
    int tls_error = SSL_ERROR_NONE;
    while ((tls ? hub_tls_receive(tls, &reader, &request, &tls_error, 10000)
                : gate_recv_message(fd, &reader, &request, 10000)) == 0) {
        if (!identity_checked) {
            if (request.type != GATE_HELLO || !hello_matches_peer(&request, peer_gate)) {
                gate_log("WARN", "tls_identity", "state=hello_mismatch gate=%s", peer_gate);
                break;
            }
            identity_checked = true;
        }
        long long started = timestamp_us(CLOCK_MONOTONIC);
        reply = (gate_message){.version = request.version, .request_id = request.request_id};
        if (peer_gate) {
            request_diagnostic diagnostic = {.barcode = (const char *)request.payload,
                                             .length = request.length};
            strcpy(diagnostic.gate, peer_gate);
            if (!tls_gate_matches(&request, peer_gate, &diagnostic)) {
                reply_text(&reply, GATE_ERROR, "gate mismatch");
                log_refusal(request.type == GATE_SCAN ? "scan" : "report", &diagnostic,
                            HUB_GATE_MISMATCH, started);
                if (request.type == GATE_SCAN)
                    prometheus_scan(peer_gate, "error",
                                    (double)(timestamp_us(CLOCK_MONOTONIC) - started) / 1000000.0);
                if (hub_tls_send(tls, &reply, &tls_error, 1000) != 0)
                    break;
                continue;
            }
        }
        /* A later HELLO must name the certificate's gate too. */
        if (request.type == GATE_HELLO && peer_gate && !hello_matches_peer(&request, peer_gate)) {
            gate_log("WARN", "tls_identity", "state=hello_mismatch gate=%s", peer_gate);
            break;
        }
        cached_reply *previous = NULL;
        for (size_t i = 0; i < 8; ++i)
            if (cache[i].valid && cache[i].id == request.request_id) {
                previous = &cache[i];
                break;
            }
        if (previous) {
            if (previous->type != request.type || previous->length != request.length ||
                memcmp(previous->payload, request.payload, request.length) != 0)
                reply_text(&reply, GATE_ERROR, "request id reused with different payload");
            else
                reply = previous->reply;
        } else if (request.type == GATE_SCAN || request.type == GATE_LOOKUP) {
            char barcode[GATE_BARCODE_MAX + 1];
            request_diagnostic diagnostic = {.gate = "unknown",
                                             .barcode = (const char *)request.payload,
                                             .length = request.length};
            if (!owner->mac_directory)
                memcpy(diagnostic.gate, gate, sizeof gate);
            hub_refusal reason = scan_barcode(owner, &request, barcode, &diagnostic);
            if (reason != HUB_REQUEST_OK) {
                reply_text(&reply, GATE_ERROR, "invalid barcode");
                if (request.type == GATE_SCAN) {
                    log_refusal("scan", &diagnostic, reason, started);
                    prometheus_scan(gate, "error",
                                    (double)(timestamp_us(CLOCK_MONOTONIC) - started) / 1000000.0);
                }
            } else {
                if (pthread_mutex_lock(&owner->metrics.store_lock) != 0)
                    break;
                gate_ticket *found = gate_store_find(&owner->store, barcode);
                bool known = found != NULL;
                admission_result decision = ADMISSION_REJECT;
                if (found && request.type == GATE_SCAN)
                    decision = admission_scan(&owner->entries[found - owner->store.items]);
                if (pthread_mutex_unlock(&owner->metrics.store_lock) != 0)
                    break;
                if (request.type == GATE_SCAN) {
                    if (metrics_record(&owner->metrics, NULL) != 0)
                        gate_log("ERROR", "metrics_record", "state=failed total=%u",
                                 atomic_load(&owner->metrics.record_failures));
                    prometheus_scan(gate,
                                    decision == ADMISSION_ERROR    ? "error"
                                    : decision == ADMISSION_ACCEPT ? "accept"
                                    : !known                       ? "reject_unknown"
                                                                   : "reject_used",
                                    (double)(timestamp_us(CLOCK_MONOTONIC) - started) / 1000000.0);
                    log_scan(diagnostic.gate, barcode,
                             decision == ADMISSION_ERROR    ? "ERROR"
                             : decision == ADMISSION_ACCEPT ? "ACCEPT"
                                                            : "REJECT",
                             started);
                    reply_text(&reply, decision == ADMISSION_ERROR ? GATE_ERROR : GATE_SCAN_REPLY,
                               decision == ADMISSION_ACCEPT  ? "ACCEPT"
                               : decision == ADMISSION_ERROR ? "ERROR"
                                                             : "REJECT");
                } else
                    reply_text(&reply, GATE_LOOKUP_REPLY, known ? "FOUND" : "MISSING");
            }
        } else if (request.type == GATE_CONFIG) {
            char hex[65];
            int has_age = 0;
            unsigned age = 0;
            int valid = !request.length || parse_gate_list(&request, hex, &has_age, &age);
            if (gate_identified && prometheus_gate_list(gate, valid && request.length ? hex : NULL,
                                                        has_age, age, valid))
                gate_log("WARN", "gate_list", "state=invalid gate=%s", gate);
            unsigned scans, tickets;
            char status[64];
            if (metrics_snapshot(&owner->metrics, NULL, &scans, &tickets) != 0)
                break;
            int length = snprintf(status, sizeof status, "scans=%u tickets=%u", scans, tickets);
            if (length < 0 || (size_t)length >= sizeof status)
                break;
            reply_text(&reply, GATE_CONFIG_REPLY, status);
            prometheus_stats(gate);
        } else if (request.type == GATE_REPORT) {
            char id[33], gate_id[64], barcode[GATE_BARCODE_MAX + 1];
            request_diagnostic diagnostic = {.gate = "unknown",
                                             .barcode = (const char *)request.payload,
                                             .length = request.length};
            hub_refusal reason = report_fields(owner, &request, id, gate_id, barcode, &diagnostic);
            if (reason != HUB_REQUEST_OK)
                reply_text(&reply, GATE_ERROR, "invalid report");
            else {
                /* Keep the stored record in its existing three-field format. */
                int recorded = reports_record(&owner->reports, id, gate_id, barcode);
                if (recorded < 0) {
                    reason = recorded == -2 ? HUB_REPORT_CONFLICT : HUB_STORAGE_FAILED;
                    reply_text(&reply, GATE_ERROR, "report rejected");
                } else {
                    if (recorded == 1) {
                        if (pthread_mutex_lock(&owner->metrics.store_lock) != 0) {
                            break;
                        }
                        gate_ticket *found = gate_store_find(&owner->store, barcode);
                        if (found)
                            (void)admission_scan(&owner->entries[found - owner->store.items]);
                        if (pthread_mutex_unlock(&owner->metrics.store_lock) != 0) {
                            break;
                        }
                        extern void status_set_duplicates(unsigned count);
                        status_set_duplicates(reports_duplicate_count(&owner->reports));
                        (void)metrics_record(&owner->metrics, NULL);
                    }
                    /* Already counted: journal offset resets must not flood the log. */
                    reply_text(&reply, GATE_REPORT_REPLY, "RECORDED");
                }
            }
            if (reason != HUB_REQUEST_OK)
                log_refusal("report", &diagnostic, reason, started);
        } else if (request.type == GATE_HELLO) {
            if (!request.length || request.length > 63 ||
                memchr(request.payload, 0, request.length))
                reply_text(&reply, GATE_ERROR, "invalid gate id");
            else {
                prometheus_connection(gate, -1);
                memcpy(gate, request.payload, request.length);
                gate[request.length] = 0;
                gate_identified = true;
                prometheus_connection(gate, 1);
                if (getenv("GATEPOST_ALERTS") && gate_watch_seen(&owner->watch, gate) != 0)
                    break;
                reply_text(&reply, GATE_HELLO_REPLY, "OK");
            }
        } else
            reply_text(&reply, GATE_ERROR, "unknown message type");
        if ((tls ? hub_tls_send(tls, &reply, &tls_error, 1000)
                 : gate_send_message(fd, &reply, 1000)) != 0)
            break;
        if (!previous) {
            cached_reply *entry = &cache[next_cache++ % 8];
            entry->id = request.request_id;
            entry->type = request.type;
            entry->length = request.length;
            memcpy(entry->payload, request.payload, request.length);
            entry->reply = reply;
            entry->valid = true;
        }
    }
    log_connection("connection_close", gate, peer);
    prometheus_connection(gate, -1);
    if (tls && tls_error != SSL_ERROR_SYSCALL && tls_error != SSL_ERROR_SSL) {
        /* Send close_notify once without waiting for the peer. */
        (void)SSL_shutdown(tls);
    }
    SSL_free(tls);
    if (close(fd) != 0)
        gate_log_errno("close_client");
}

static void serve(hub *owner, accepted_client accepted) {
    int fd = accepted.fd;
    if (owner->tls_context) {
        char peer_gate[64];
        const char *reason;
        SSL *tls = hub_tls_accept(owner->tls_context, fd, peer_gate, NULL, 1000, &reason);
        if (tls) {
            hub_tls_success_note(0, &accepted.address);
            serve_binary(owner, fd, tls, peer_gate, &accepted.address);
        } else {
            hub_tls_failure_note(0, &accepted.address, reason);
            (void)close(fd);
        }
        return;
    }
    enum { PROBE_DEADLINE_US = 100000 };
    unsigned char first[4];
    long long until = timestamp_us(CLOCK_MONOTONIC) + PROBE_DEADLINE_US;
    ssize_t count = -1;
    for (;;) {
        long long remaining = until - timestamp_us(CLOCK_MONOTONIC);
        if (remaining <= 0)
            break;
        struct timeval timeout = {.tv_sec = (time_t)(remaining / 1000000),
                                  .tv_usec = (suseconds_t)(remaining % 1000000)};
        if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) != 0)
            break;
        count = recv(fd, first, sizeof first, MSG_PEEK | MSG_WAITALL);
        if (count < 0 && errno == EINTR)
            continue;
        break;
    }
    struct timeval no_timeout = {0};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &no_timeout, sizeof no_timeout) != 0 ||
        count != (ssize_t)sizeof first) {
        gate_log("WARN", "protocol_probe", "state=incomplete bytes=%zd deadline_ms=100",
                 count > 0 ? count : 0);
        (void)close(fd);
        return;
    }
    if (memcmp(first, "GTP1", 4) == 0)
        serve_binary(owner, fd, NULL, NULL, &accepted.address);
    else {
        extern void status_note_legacy(const struct sockaddr_in *peer);
        status_note_legacy(&accepted.address);
        serve_line(owner, fd, &accepted.address);
    }
}

static void *connection_thread(void *argument) {
    client *connection = argument;
    serve(connection->owner, connection->accepted);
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

static int queue_put(queue *q, accepted_client accepted) {
    if (pthread_mutex_lock(&q->mutex) != 0)
        return -1;
    while (q->count == QUEUE_SIZE)
        if (pthread_cond_wait(&q->not_full, &q->mutex) != 0) {
            pthread_mutex_unlock(&q->mutex);
            return -1;
        }
    q->sockets[q->tail] = accepted;
    q->tail = (q->tail + 1) % QUEUE_SIZE;
    ++q->count;
    prometheus_queue(q->count);
    int result = pthread_cond_signal(&q->not_empty);
    if (pthread_mutex_unlock(&q->mutex) != 0)
        return -1;
    return result == 0 ? 0 : -1;
}

static int queue_get(queue *q, accepted_client *accepted) {
    if (pthread_mutex_lock(&q->mutex) != 0)
        return -1;
    while (q->count == 0)
        if (pthread_cond_wait(&q->not_empty, &q->mutex) != 0) {
            pthread_mutex_unlock(&q->mutex);
            return -1;
        }
    *accepted = q->sockets[q->head];
    q->head = (q->head + 1) % QUEUE_SIZE;
    --q->count;
    prometheus_queue(q->count);
    int result = pthread_cond_signal(&q->not_full);
    if (pthread_mutex_unlock(&q->mutex) != 0 || result != 0) {
        close(accepted->fd);
        return -1;
    }
    return 0;
}

static void *pool_worker(void *argument) {
    hub *owner = argument;
    for (;;) {
        accepted_client accepted;
        if (queue_get(&owner->work, &accepted) < 0)
            break;
        serve(owner, accepted);
    }
    return NULL;
}

int dc_probe_start(gate_watch *watch);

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
    const char *tls_error = hub_tls_configure(&owner.tls_context);
    if (tls_error) {
        gate_log("ERROR", "startup", "state=failed reason=%s", tls_error);
        return 1;
    }
    owner.admission_mode = ADMISSION_MUTEX;
    owner.mac_directory = getenv("GATEPOST_MAC_KEY_DIR");
    int listener = -1;
    unsigned char *start_bytes = NULL;
    size_t start_length = 0;
    if (read_list(argv[1], &start_bytes, &start_length) != 0) {
        gate_log_errno("tickets");
        goto finish;
    }
    if (gate_store_load_bytes(&owner.store, (const char *)start_bytes, start_length) != 0) {
        free(start_bytes);
        gate_log_errno("tickets");
        goto finish;
    }
    season_snapshot *first = season_snapshot_new(start_bytes, start_length);
    if (!first) {
        free(start_bytes);
        gate_log_errno("tickets");
        goto finish;
    }
    (void)season_snapshot_swap(first);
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
    char report_path[512];
    const char *configured_reports = getenv("GATEPOST_REPORT_FILE");
    int report_length = snprintf(report_path, sizeof report_path, "%s%s",
                                 configured_reports ? configured_reports : argv[1],
                                 configured_reports ? "" : ".reports");
    if (report_length < 0 || (size_t)report_length >= sizeof report_path ||
        reports_init(&owner.reports, report_path, &owner.store, owner.entries) != 0) {
        gate_log_errno("reports_init");
        goto finish;
    }
    status_set_duplicates(reports_duplicate_count(&owner.reports));
    if (getenv("GATEPOST_ALERTS") &&
        gate_watch_start(&owner.watch, getenv("GATEPOST_HUB_CONFIG")) != 0) {
        gate_log_errno("gate_watch_start");
        goto finish;
    }
    if (getenv("GATEPOST_STATUS") && status_start(owner.tls_context) != 0) {
        gate_log_errno("status_start");
        goto finish;
    }
    if (getenv("GATEPOST_SYNC") && hub_sync_start(season_install, &owner) != 0) {
        gate_log_errno("hub_sync_start");
        goto finish;
    }
    if (getenv("GATEPOST_DC_PROBE") &&
        dc_probe_start(getenv("GATEPOST_ALERTS") ? &owner.watch : NULL) != 0) {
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
    gate_log("INFO", "gate_listener", owner.tls_context ? "state=tls" : "state=plaintext");
    printf("listening=%s:%ld mode=%s workers=%d queue=%d\n",
           getenv("GATEPOST_LISTEN_ALL") ? "0.0.0.0" : "127.0.0.1", port, argv[3],
           pooled ? WORKERS : 0, pooled ? QUEUE_SIZE : 0);
    if (fflush(stdout) != 0)
        goto finish;
    for (;;) {
        struct sockaddr_in address = {0};
        socklen_t address_length = sizeof address;
        int fd = accept(listener, (struct sockaddr *)&address, &address_length);
        if (fd < 0) {
            if (errno == EINTR)
                continue;
            gate_log_errno("accept");
            goto finish;
        }
        accepted_client accepted = {.fd = fd, .address = address};
        if (pooled) {
            if (queue_put(&owner.work, accepted) != 0) {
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
            *connection = (client){.owner = &owner, .accepted = accepted};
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
    SSL_CTX_free(owner.tls_context);
    if (listener >= 0)
        (void)close(listener);
    /* Keep worker-owned state live until process exit. */
    exit(1);
}
