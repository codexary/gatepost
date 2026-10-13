#define _POSIX_C_SOURCE 200809L
#include "offline.h"
#include "durable.h"
#include "report.h"
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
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
int offline_record(const char *path, const char *gate_id, const char *barcode) {
    if (!path || !gate_id || strlen(gate_id) > 63 || strpbrk(gate_id, " \t\r\n") || !barcode ||
        strlen(barcode) > GATE_BARCODE_MAX)
        return -1;
    unsigned char random[16];
    if (read_random(random) != 0)
        return -1;
    char id[33], line[GATE_REPORT_LINE_SIZE];
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < 16; ++i) {
        id[i * 2] = digits[random[i] >> 4];
        id[i * 2 + 1] = digits[random[i] & 15];
    }
    id[32] = 0;
    int length = snprintf(line, sizeof line, "%s %s %s\n", id, gate_id, barcode);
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
                      char barcode[GATE_BARCODE_MAX + 1]) {
    char extra;
    if (sscanf(line, GATE_REPORT_FIELDS, id, gate_id, barcode, &extra) != 3 || strlen(id) != 32)
        return -1;
    for (size_t i = 0; i < 32; ++i)
        if (!((id[i] >= '0' && id[i] <= '9') || (id[i] >= 'a' && id[i] <= 'f')))
            return -1;
    return 0;
}
int offline_restore(const char *path, gate_store *store, gate_mapped *mapped) {
    FILE *file = fopen(path, "r");
    if (!file)
        return errno == ENOENT ? 0 : -1;
    char line[GATE_REPORT_LINE_SIZE], id[33], gate_id[64], barcode[GATE_BARCODE_MAX + 1];
    int result = 0;
    while (fgets(line, sizeof line, file)) {
        if (!strchr(line, '\n') || parse_line(line, id, gate_id, barcode) != 0) {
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
int offline_upload_next(const char *path, long *offset, hub_endpoint *hub) {
    FILE *file = fopen(path, "r");
    if (!file)
        return errno == ENOENT ? 0 : -1;
    if (fseek(file, *offset, SEEK_SET) != 0) {
        fclose(file);
        return -1;
    }
    char line[GATE_REPORT_LINE_SIZE], id[33], gate_id[64], barcode[GATE_BARCODE_MAX + 1];
    if (!fgets(line, sizeof line, file)) {
        int failed = ferror(file);
        fclose(file);
        return failed ? -1 : 0;
    }
    long next = ftell(file);
    int valid = next >= 0 && strchr(line, '\n') && parse_line(line, id, gate_id, barcode) == 0;
    if (fclose(file) != 0 || !valid)
        return -1;
    if (hub_report(hub, id, gate_id, barcode) != 0)
        return -1;
    *offset = next;
    return 1;
}
