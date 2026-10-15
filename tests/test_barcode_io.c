#define _POSIX_C_SOURCE 200809L
#include "device.h"
#include "offline.h"
#include "reports.h"
#include "unity.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char barcode[513], gate_id[64];
static int uploaded, send_failed;

void setUp(void) {
    memset(barcode, 'X', 511);
    barcode[511] = '\0';
    memset(gate_id, 'g', sizeof gate_id - 1);
    gate_id[sizeof gate_id - 1] = '\0';
    uploaded = 0;
    send_failed = 0;
}
void tearDown(void) {}

/* Observe what the journal passes to the network client. */
int hub_report(hub_endpoint *hub, const char *id, const char *gate, const char *ticket,
               const char *mac) {
    if (hub->mac_enabled) {
        TEST_ASSERT_NOT_NULL(mac);
        TEST_ASSERT_EQUAL_INT(64, (int)strlen(mac));
        unsigned char expected[crypto_auth_hmacsha256_BYTES],
            received[crypto_auth_hmacsha256_BYTES];
        TEST_ASSERT_EQUAL_INT(0, gate_report_mac(gate, id, ticket, hub->mac_key, expected));
        TEST_ASSERT_EQUAL_INT(0,
                              sodium_hex2bin(received, sizeof received, mac, 64, NULL, NULL, NULL));
        TEST_ASSERT_EQUAL_MEMORY(expected, received, sizeof received);
    } else {
        TEST_ASSERT_NULL(mac);
    }
    TEST_ASSERT_EQUAL_INT(32, (int)strlen(id));
    TEST_ASSERT_EQUAL_STRING(gate_id, gate);
    TEST_ASSERT_EQUAL_STRING(barcode, ticket);
    ++uploaded;
    return send_failed ? -1 : 0;
}

static void temporary_file(char *path) {
    int fd = mkstemp(path);
    TEST_ASSERT(fd >= 0);
    TEST_ASSERT_EQUAL_INT(0, close(fd));
}

static void reports_round_trip(void) {
    char path[] = "/tmp/gatepost-reports-XXXXXX";
    temporary_file(path);
    gate_store tickets = {0};
    report_store reports;
    const char *id = "0123456789abcdef0123456789abcdef";
    TEST_ASSERT_EQUAL_INT(0, reports_init(&reports, path, &tickets, NULL));
    TEST_ASSERT_EQUAL_INT(1, reports_record(&reports, id, gate_id, barcode));
    TEST_ASSERT_EQUAL_STRING(barcode, reports.entries[0].barcode);
    reports_free(&reports);
    TEST_ASSERT_EQUAL_INT(0, reports_init(&reports, path, &tickets, NULL));
    TEST_ASSERT_EQUAL_INT(1, (int)reports.count);
    TEST_ASSERT_EQUAL_STRING(barcode, reports.entries[0].barcode);
    TEST_ASSERT_EQUAL_INT(0, reports_record(&reports, id, gate_id, barcode));
    /* Model an append that survived without its in-memory index entry. */
    reports.count = 0;
    TEST_ASSERT_EQUAL_INT(0, reports_record(&reports, id, gate_id, barcode));
    barcode[511] = 'X';
    barcode[512] = '\0';
    TEST_ASSERT_EQUAL_INT(-1, reports_record(&reports, id, gate_id, barcode));
    reports_free(&reports);
    FILE *file = fopen(path, "w");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT(fprintf(file, "%s gate %s\n", id, barcode) > 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
    TEST_ASSERT_EQUAL_INT(-1, reports_init(&reports, path, &tickets, NULL));
    reports_free(&reports);
    TEST_ASSERT_EQUAL_INT(0, remove(path));
}

static void offline_round_trip(void) {
    char path[] = "/tmp/gatepost-offline-XXXXXX";
    temporary_file(path);
    TEST_ASSERT_EQUAL_INT(0, offline_record(path, gate_id, barcode, NULL));
    gate_ticket ticket = {.barcode = barcode};
    gate_store store = {.items = &ticket, .count = 1};
    gate_mapped mapped = {0};
    TEST_ASSERT_EQUAL_INT(0, offline_restore(path, &store, &mapped));
    TEST_ASSERT(ticket.used);
    offline_cursor cursor = {0};
    hub_endpoint hub = {0};
    TEST_ASSERT_EQUAL_INT(1, offline_upload_next(path, &cursor, &hub));
    TEST_ASSERT_EQUAL_INT(1, uploaded);
    TEST_ASSERT_EQUAL_INT(0, offline_upload_next(path, &cursor, &hub));
    barcode[511] = 'X';
    barcode[512] = '\0';
    TEST_ASSERT_EQUAL_INT(-1, offline_record(path, gate_id, barcode, NULL));
    FILE *file = fopen(path, "w");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT(fprintf(file, "%032d gate %s\n", 0, barcode) > 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
    TEST_ASSERT_EQUAL_INT(-1, offline_restore(path, &store, &mapped));
    cursor.offset = 0;
    TEST_ASSERT_EQUAL_INT(-1, offline_upload_next(path, &cursor, &hub));
    TEST_ASSERT_EQUAL_INT(1, uploaded);
    TEST_ASSERT_EQUAL_INT(0, (int)cursor.offset);
    TEST_ASSERT_EQUAL_INT(0, remove(path));
}

static void authenticated_offline_boundary(void) {
    char path[] = "/tmp/gatepost-authenticated-XXXXXX";
    temporary_file(path);
    hub_endpoint hub = {.mac_enabled = 1};
    TEST_ASSERT(sodium_init() >= 0);
    randombytes_buf(hub.mac_key, sizeof hub.mac_key);
    TEST_ASSERT_EQUAL_INT(0, offline_record(path, gate_id, barcode, &hub));
    gate_ticket ticket = {.barcode = barcode};
    gate_store store = {.items = &ticket, .count = 1};
    gate_mapped mapped = {0};
    TEST_ASSERT_EQUAL_INT(0, offline_restore(path, &store, &mapped));
    TEST_ASSERT(ticket.used);
    offline_cursor cursor = {0};
    TEST_ASSERT_EQUAL_INT(1, offline_upload_next(path, &cursor, &hub));
    TEST_ASSERT_EQUAL_INT(1, uploaded);
    TEST_ASSERT_EQUAL_INT(0, offline_upload_next(path, &cursor, &hub));
    sodium_memzero(hub.mac_key, sizeof hub.mac_key);
    TEST_ASSERT_EQUAL_INT(0, remove(path));
}

static void offline_retry_and_replacement(void) {
    char path[] = "/tmp/gatepost-offset-XXXXXX";
    temporary_file(path);
    offline_cursor cursor = {0};
    hub_endpoint hub = {0};
    /* Even an empty journal establishes an identity. */
    TEST_ASSERT_EQUAL_INT(OFFLINE_UPLOAD_IDLE, offline_upload_next(path, &cursor, &hub));
    TEST_ASSERT(cursor.identity_known);
    TEST_ASSERT_EQUAL_INT(0, offline_record(path, gate_id, barcode, NULL));
    send_failed = 1;
    TEST_ASSERT_EQUAL_INT(OFFLINE_UPLOAD_SEND_FAILED, offline_upload_next(path, &cursor, &hub));
    TEST_ASSERT_EQUAL_INT(0, (int)cursor.offset);
    send_failed = 0;
    TEST_ASSERT_EQUAL_INT(OFFLINE_UPLOAD_SENT, offline_upload_next(path, &cursor, &hub));
    long end = cursor.offset;
    char replacement[] = "/tmp/gatepost-replacement-XXXXXX";
    temporary_file(replacement);
    TEST_ASSERT_EQUAL_INT(0, offline_record(replacement, gate_id, barcode, NULL));
    TEST_ASSERT_EQUAL_INT(0, offline_record(replacement, gate_id, barcode, NULL));
    TEST_ASSERT_EQUAL_INT(0, rename(replacement, path));
    /* A larger replacement must also restart at its first record. */
    TEST_ASSERT_EQUAL_INT(OFFLINE_UPLOAD_SENT, offline_upload_next(path, &cursor, &hub));
    TEST_ASSERT_EQUAL_INT((int)end, (int)cursor.offset);
    TEST_ASSERT_EQUAL_INT(OFFLINE_UPLOAD_SENT, offline_upload_next(path, &cursor, &hub));
    TEST_ASSERT_EQUAL_INT((int)(2 * end), (int)cursor.offset);
    TEST_ASSERT_EQUAL_INT(0, truncate(path, 0));
    TEST_ASSERT_EQUAL_INT(OFFLINE_UPLOAD_IDLE, offline_upload_next(path, &cursor, &hub));
    TEST_ASSERT_EQUAL_INT(0, (int)cursor.offset);
    TEST_ASSERT_EQUAL_INT(0, remove(path));
}

static void scanner_boundary(device_kind kind, const char *ending) {
    int fds[2];
    TEST_ASSERT_EQUAL_INT(0, pipe(fds));
    const char *prefix = kind == DEVICE_SIM_SCANNER ? "SCAN " : "";
    FILE *writer = fdopen(fds[1], "w");
    TEST_ASSERT_NOT_NULL(writer);
    TEST_ASSERT(fprintf(writer, "%s%s%s%s%sX%s%sGP-000000000001%s", prefix, barcode, ending, prefix,
                        barcode, ending, prefix, ending) > 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(writer));
    device_scanner scanner = {.spec = {.kind = kind}, .fd = fds[0], .wake_fd = -1};
    char result[512];
    int decisions = 0;
    /* Read one byte per call, including the line after the oversized scan. */
    for (int i = 0; i < 1100 && decisions < (kind == DEVICE_SIM_SCANNER ? 2 : 3); ++i) {
        int ready = device_scanner_next(&scanner, result, sizeof result, 0);
        TEST_ASSERT(ready >= 0);
        if (!ready)
            continue;
        if (decisions == 0)
            TEST_ASSERT_EQUAL_STRING(barcode, result);
        else if (kind != DEVICE_SIM_SCANNER && decisions == 1)
            TEST_ASSERT_EQUAL_STRING("", result);
        else
            TEST_ASSERT_EQUAL_STRING("GP-000000000001", result);
        ++decisions;
    }
    TEST_ASSERT_EQUAL_INT(kind == DEVICE_SIM_SCANNER ? 2 : 3, decisions);
    TEST_ASSERT_EQUAL_INT(0, close(fds[0]));
}

static void stdin_boundaries(void) {
    scanner_boundary(DEVICE_STDIN, "\n");
    scanner_boundary(DEVICE_STDIN, "\r\n");
}
static void simulator_boundaries(void) { scanner_boundary(DEVICE_SIM_SCANNER, "\n"); }

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(reports_round_trip);
    RUN_TEST(offline_round_trip);
    RUN_TEST(authenticated_offline_boundary);
    RUN_TEST(offline_retry_and_replacement);
    RUN_TEST(stdin_boundaries);
    RUN_TEST(simulator_boundaries);
    return UNITY_END();
}
