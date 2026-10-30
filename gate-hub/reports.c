#define _POSIX_C_SOURCE 200809L
#include "reports.h"
#include "durable.h"
#include "report.h"
#include "security.h"
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

hub_refusal reports_verify_mac(const char *directory, const char *id, const char *gate_id,
                               const char *barcode, const char *hex) {
    if (!hex || !*hex)
        return HUB_MAC_MISSING;
    if (strlen(hex) != 64)
        return HUB_MAC_INVALID;
    for (size_t i = 0; i < 64; ++i)
        if (!((hex[i] >= '0' && hex[i] <= '9') || (hex[i] >= 'a' && hex[i] <= 'f')))
            return HUB_MAC_INVALID;
    unsigned char key[crypto_auth_hmacsha256_KEYBYTES];
    unsigned char expected[crypto_auth_hmacsha256_BYTES], received[crypto_auth_hmacsha256_BYTES];
    hub_refusal reason = HUB_REQUEST_OK;
    if (gate_mac_key_load(directory, "hub", gate_id, key) != 0)
        reason = HUB_UNKNOWN_GATE;
    else if (gate_report_mac(gate_id, id, barcode, key, expected) != 0)
        reason = HUB_INVALID_REPORT;
    else if (sodium_hex2bin(received, sizeof received, hex, 64, NULL, NULL, NULL) != 0 ||
             sodium_memcmp(expected, received, sizeof expected) != 0)
        reason = HUB_MAC_INVALID;
    sodium_memzero(key, sizeof key);
    sodium_memzero(expected, sizeof expected);
    sodium_memzero(received, sizeof received);
    return reason;
}

static int valid_id(const char *id) {
    if (strlen(id) != 32)
        return 0;
    for (size_t i = 0; i < 32; ++i)
        if (!((id[i] >= '0' && id[i] <= '9') || (id[i] >= 'a' && id[i] <= 'f')))
            return 0;
    return 1;
}
static int valid_text(const char *text, size_t max) {
    return text && *text && strlen(text) <= max && !strpbrk(text, " \t\r\n");
}
static int add_entry(report_store *reports, const char *id, const char *gate_id,
                     const char *barcode) {
    if (reports->count == reports->capacity) {
        size_t capacity = reports->capacity ? reports->capacity * 2 : 32;
        report_entry *next = realloc(reports->entries, capacity * sizeof *next);
        if (!next)
            return -1;
        reports->entries = next;
        reports->capacity = capacity;
    }
    int duplicate = 0;
    for (size_t i = 0; i < reports->count; ++i)
        if (strcmp(reports->entries[i].barcode, barcode) == 0 &&
            strcmp(reports->entries[i].gate_id, gate_id) != 0) {
            duplicate = 1;
            break;
        }
    reports->duplicates += (unsigned)duplicate;
    report_entry *entry = &reports->entries[reports->count++];
    snprintf(entry->id, sizeof entry->id, "%s", id);
    snprintf(entry->gate_id, sizeof entry->gate_id, "%s", gate_id);
    snprintf(entry->barcode, sizeof entry->barcode, "%s", barcode);
    return 0;
}
static void mark_used(gate_store *tickets, admission *admissions, const char *barcode) {
    gate_ticket *ticket = gate_store_find(tickets, barcode);
    if (ticket)
        (void)admission_scan(&admissions[ticket - tickets->items]);
}
static int write_all(int fd, const char *line, size_t length) {
    while (length) {
        ssize_t n = write(fd, line, length);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        line += n;
        length -= (size_t)n;
    }
    return 0;
}
int reports_init(report_store *reports, const char *path, gate_store *tickets,
                 admission *admissions) {
    if (!reports || !path || strlen(path) >= sizeof reports->path)
        return -1;
    *reports = (report_store){0};
    if (pthread_mutex_init(&reports->lock, NULL) != 0)
        return -1;
    reports->initialized = 1;
    strcpy(reports->path, path);
    FILE *file = fopen(path, "r");
    if (!file)
        return errno == ENOENT ? 0 : -1;
    char line[GATE_REPORT_STORED_LINE_SIZE], id[33], gate_id[64], barcode[GATE_BARCODE_MAX + 1],
        extra;
    int result = 0;
    while (fgets(line, sizeof line, file)) {
        if (!strchr(line, '\n') ||
            sscanf(line, GATE_REPORT_FIELDS, id, gate_id, barcode, &extra) != 3 || !valid_id(id) ||
            !valid_text(gate_id, 63) || !valid_text(barcode, GATE_BARCODE_MAX) ||
            add_entry(reports, id, gate_id, barcode) != 0) {
            result = -1;
            break;
        }
        mark_used(tickets, admissions, barcode);
    }
    if (ferror(file))
        result = -1;
    if (fclose(file) != 0)
        result = -1;
    return result;
}
static int disk_lookup(const char *path, const char *id, const char *gate_id, const char *barcode) {
    FILE *file = fopen(path, "r");
    if (!file)
        return errno == ENOENT ? 0 : -1;
    char line[GATE_REPORT_STORED_LINE_SIZE], stored_id[33], stored_gate[64],
        stored_barcode[GATE_BARCODE_MAX + 1], extra;
    int result = 0;
    while (fgets(line, sizeof line, file)) {
        if (!strchr(line, '\n') ||
            sscanf(line, GATE_REPORT_FIELDS, stored_id, stored_gate, stored_barcode, &extra) != 3) {
            result = -1;
            break;
        }
        if (strcmp(stored_id, id) == 0) {
            result =
                strcmp(stored_gate, gate_id) == 0 && strcmp(stored_barcode, barcode) == 0 ? 1 : -2;
            break;
        }
    }
    if (ferror(file))
        result = -1;
    if (fclose(file) != 0)
        result = -1;
    return result;
}
int reports_record(report_store *reports, const char *id, const char *gate_id,
                   const char *barcode) {
    if (!valid_id(id) || !valid_text(gate_id, 63) || !valid_text(barcode, GATE_BARCODE_MAX))
        return -1;
    if (pthread_mutex_lock(&reports->lock) != 0)
        return -1;
    for (size_t i = 0; i < reports->count; ++i)
        if (strcmp(reports->entries[i].id, id) == 0) {
            int same = strcmp(reports->entries[i].gate_id, gate_id) == 0 &&
                       strcmp(reports->entries[i].barcode, barcode) == 0;
            pthread_mutex_unlock(&reports->lock);
            return same ? 0 : -2;
        }
    /* A previous append may have survived an in-memory index failure. */
    int on_disk = disk_lookup(reports->path, id, gate_id, barcode);
    if (on_disk != 0) {
        pthread_mutex_unlock(&reports->lock);
        return on_disk == 1 ? 0 : on_disk;
    }
    if (reports->count == reports->capacity) {
        size_t capacity = reports->capacity ? reports->capacity * 2 : 32;
        report_entry *next = realloc(reports->entries, capacity * sizeof *next);
        if (!next) {
            pthread_mutex_unlock(&reports->lock);
            return -1;
        }
        reports->entries = next;
        reports->capacity = capacity;
    }
    char line[GATE_REPORT_STORED_LINE_SIZE];
    int length = snprintf(line, sizeof line, "%s %s %s\n", id, gate_id, barcode);
    if (length <= 0 || (size_t)length >= sizeof line) {
        pthread_mutex_unlock(&reports->lock);
        return -1;
    }
    int fd = open(reports->path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
    if (fd < 0) {
        pthread_mutex_unlock(&reports->lock);
        return -1;
    }
    int failed = write_all(fd, line, (size_t)length) != 0 || fsync(fd) != 0;
    if (close(fd) != 0)
        failed = 1;
    /* The file may be new, from this call or from a run that stopped before syncing the
       directory, so the directory is synced until one sync succeeds. */
    if (!failed && !reports->directory_synced) {
        if (gate_sync_parent(reports->path) != 0)
            failed = 1;
        else
            reports->directory_synced = 1;
    }
    if (failed) {
        pthread_mutex_unlock(&reports->lock);
        return -1;
    }
    int result = add_entry(reports, id, gate_id, barcode);
    pthread_mutex_unlock(&reports->lock);
    return result == 0 ? 1 : -1;
}
unsigned reports_duplicate_count(report_store *reports) {
    if (pthread_mutex_lock(&reports->lock) != 0)
        return 0;
    unsigned count = reports->duplicates;
    (void)pthread_mutex_unlock(&reports->lock);
    return count;
}
int reports_barcodes_copy(report_store *reports, char (**barcodes)[GATE_BARCODE_MAX + 1],
                          size_t *count) {
    int rc = pthread_mutex_lock(&reports->lock);
    if (rc) {
        errno = rc;
        return -1;
    }
    size_t length = reports->count;
    char(*copy)[GATE_BARCODE_MAX + 1] = NULL;
    if (length) {
        if (length > SIZE_MAX / sizeof *copy) {
            pthread_mutex_unlock(&reports->lock);
            errno = ENOMEM;
            return -1;
        }
        copy = malloc(length * sizeof *copy);
        if (!copy) {
            pthread_mutex_unlock(&reports->lock);
            return -1;
        }
        for (size_t i = 0; i < length; ++i)
            strcpy(copy[i], reports->entries[i].barcode);
    }
    pthread_mutex_unlock(&reports->lock);
    *barcodes = copy;
    *count = length;
    return 0;
}
void reports_free(report_store *reports) {
    free(reports->entries);
    if (reports->initialized)
        (void)pthread_mutex_destroy(&reports->lock);
    *reports = (report_store){0};
}
