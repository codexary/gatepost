#define _POSIX_C_SOURCE 200809L
#include "offline.h"
#include "durable.h"
#include "log.h"
#include "report.h"
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int read_random(unsigned char bytes[16]) {
    int fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    size_t used = 0;
    while (used < 16) {
        ssize_t n = read(fd, bytes + used, 16 - used);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            close(fd);
            return -1;
        }
        used += (size_t)n;
    }
    return close(fd);
}
static int write_all(int fd, const char *data, size_t size) {
    while (size) {
        ssize_t n = write(fd, data, size);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        data += n;
        size -= (size_t)n;
    }
    return 0;
}
/* Set once a directory sync succeeds; gated records offline admissions from its one scan loop. */
static int directory_synced;
int offline_record(const char *path, const char *gate_id, const char *barcode,
                   const hub_endpoint *hub) {
    if (!path || !gate_id || strlen(gate_id) > 63 || strpbrk(gate_id, " \t\r\n") || !barcode ||
        strlen(barcode) > GATE_BARCODE_MAX)
        return -1;
    unsigned char random[16];
    if (read_random(random) != 0)
        return -1;
    char id[33], line[GATE_REPORT_LINE_SIZE], mac_hex[65] = {0};
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < 16; ++i) {
        id[i * 2] = digits[random[i] >> 4];
        id[i * 2 + 1] = digits[random[i] & 15];
    }
    id[32] = 0;
    if (hub && hub->mac_enabled) {
        unsigned char mac[crypto_auth_hmacsha256_BYTES];
        if (gate_report_mac(gate_id, id, barcode, hub->mac_key, mac) != 0)
            return -1;
        sodium_bin2hex(mac_hex, sizeof mac_hex, mac, sizeof mac);
        sodium_memzero(mac, sizeof mac);
    }
    int length = snprintf(line, sizeof line, "%s %s %s%s%s\n", id, gate_id, barcode,
                          mac_hex[0] ? " " : "", mac_hex);
    sodium_memzero(mac_hex, sizeof mac_hex);
    if (length <= 0 || (size_t)length >= sizeof line)
        return -1;
    int fd = open(path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
    if (fd < 0)
        return -1;
    int failed = write_all(fd, line, (size_t)length) != 0 || fsync(fd) != 0;
    if (close(fd) != 0)
        failed = 1;
    /* The log may be new, from this call or from a run that stopped before syncing the
       directory, so the directory is synced until one sync succeeds. */
    if (!failed && !directory_synced) {
        if (gate_sync_parent(path) != 0)
            failed = 1;
        else
            directory_synced = 1;
    }
    return failed ? -1 : 0;
}
static int parse_line(const char *line, char id[33], char gate_id[64],
                      char barcode[GATE_BARCODE_MAX + 1], char mac[65]) {
    char extra;
    int fields = sscanf(line, "%32s %63s %" GATE_REPORT_STRINGIFY(GATE_BARCODE_MAX) "s %64s %c", id,
                        gate_id, barcode, mac, &extra);
    if ((fields != 3 && fields != 4) || strlen(id) != 32)
        return -1;
    if (fields == 3)
        mac[0] = 0;
    else {
        if (strlen(mac) != 64)
            return -1;
        for (size_t i = 0; i < 64; ++i)
            if (!((mac[i] >= '0' && mac[i] <= '9') || (mac[i] >= 'a' && mac[i] <= 'f')))
                return -1;
    }
    for (size_t i = 0; i < 32; ++i)
        if (!((id[i] >= '0' && id[i] <= '9') || (id[i] >= 'a' && id[i] <= 'f')))
            return -1;
    return 0;
}
int offline_restore(const char *path, gate_store *store, gate_mapped *mapped) {
    FILE *file = fopen(path, "r");
    if (!file)
        return errno == ENOENT ? 0 : -1;
    char line[GATE_REPORT_LINE_SIZE], id[33], gate_id[64], barcode[GATE_BARCODE_MAX + 1], mac[65];
    int result = 0;
    while (fgets(line, sizeof line, file)) {
        if (!strchr(line, '\n') || parse_line(line, id, gate_id, barcode, mac) != 0) {
            result = -1;
            break;
        }
        if (mapped->map)
            (void)gate_mapped_use(mapped, barcode);
        else
            (void)gate_store_use(store, barcode);
    }
    if (ferror(file))
        result = -1;
    if (fclose(file) != 0)
        result = -1;
    return result;
}
static int unreadable_journal(FILE *file) {
    int saved_errno = errno;
    (void)fclose(file);
    errno = saved_errno;
    return OFFLINE_UPLOAD_UNREADABLE;
}
int offline_upload_next(const char *path, offline_cursor *cursor, hub_endpoint *hub) {
    FILE *file = fopen(path, "r");
    if (!file)
        return errno == ENOENT ? OFFLINE_UPLOAD_IDLE : OFFLINE_UPLOAD_UNREADABLE;
    struct stat status;
    if (fstat(fileno(file), &status) != 0)
        return unreadable_journal(file);
    const char *reason = NULL;
    if (cursor->identity_known &&
        (cursor->device != status.st_dev || cursor->inode != status.st_ino))
        reason = "journal_replaced";
    else if (cursor->offset > status.st_size)
        reason = "journal_shorter";
    if (reason) {
        gate_log("WARN", "offline_upload", "state=offset_reset reason=%s offset=%ld size=%lld",
                 reason, cursor->offset, (long long)status.st_size);
        cursor->offset = 0;
    }
    cursor->device = status.st_dev;
    cursor->inode = status.st_ino;
    cursor->identity_known = 1;
    if (fseek(file, cursor->offset, SEEK_SET) != 0)
        return unreadable_journal(file);
    char line[GATE_REPORT_LINE_SIZE], id[33], gate_id[64], barcode[GATE_BARCODE_MAX + 1], mac[65];
    if (!fgets(line, sizeof line, file)) {
        if (ferror(file))
            return unreadable_journal(file);
        if (fclose(file) != 0)
            return OFFLINE_UPLOAD_UNREADABLE;
        return OFFLINE_UPLOAD_IDLE;
    }
    if (ferror(file))
        return unreadable_journal(file);
    long next = ftell(file);
    if (next < 0)
        return unreadable_journal(file);
    int valid = strchr(line, '\n') && parse_line(line, id, gate_id, barcode, mac) == 0;
    if (fclose(file) != 0)
        return OFFLINE_UPLOAD_UNREADABLE;
    if (!valid)
        return OFFLINE_UPLOAD_INVALID;
    int result = hub_report(hub, id, gate_id, barcode, mac[0] ? mac : NULL);
    if (result == HUB_REPORT_REFUSED)
        return OFFLINE_UPLOAD_REFUSED;
    if (result != 0)
        return OFFLINE_UPLOAD_SEND_FAILED;
    cursor->offset = next;
    return OFFLINE_UPLOAD_SENT;
}
