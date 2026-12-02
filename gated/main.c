#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "arp_watch.h"
#include "device.h"
#include "hub.h"
#include "log.h"
#include "mapped.h"
#include "offline.h"
#include "ticket_sync.h"
#include "tickets.h"
#include "tls.h"
#include "tls_name.h"
#include "verify.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef HAVE_SYSTEMD
#include <systemd/sd-daemon.h>
#endif

static volatile sig_atomic_t stop_requested;
static volatile sig_atomic_t reload_requested;
static volatile sig_atomic_t child_changed;
static int wake_fd = -1;

static long long elapsed_us(struct timespec start, struct timespec end) {
    return ((long long)(end.tv_sec - start.tv_sec) * 1000000000LL + end.tv_nsec - start.tv_nsec) /
           1000;
}

static const char *journal_errno_name(int error, char number[32]) {
    static const struct {
        int error;
        const char *name;
    } names[] = {{EACCES, "EACCES"},       {EPERM, "EPERM"},
                 {EISDIR, "EISDIR"},       {EIO, "EIO"},
                 {EBADF, "EBADF"},         {EINTR, "EINTR"},
                 {ELOOP, "ELOOP"},         {EMFILE, "EMFILE"},
                 {ENFILE, "ENFILE"},       {ENOMEM, "ENOMEM"},
                 {ENOTDIR, "ENOTDIR"},     {ENAMETOOLONG, "ENAMETOOLONG"},
                 {EOVERFLOW, "EOVERFLOW"}, {ESPIPE, "ESPIPE"},
                 {EINVAL, "EINVAL"}};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i)
        if (names[i].error == error)
            return names[i].name;
    (void)snprintf(number, 32, "%d", error);
    return number;
}

static uint64_t gate_id_hash(const char *gate_id) {
    uint64_t hash = UINT64_C(14695981039346656037);
    for (const unsigned char *p = (const unsigned char *)gate_id; *p; ++p) {
        hash ^= *p;
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

/* Validate and atomically install a sorted ticket list. */
static int sync_rewrite(const char *source, const char *destination) {
    gate_store next = {0};
    if (gate_store_load(&next, source) != 0)
        return -1;
    size_t length = strlen(destination);
    char *temporary = malloc(length + sizeof ".XXXXXX");
    if (!temporary) {
        gate_store_free(&next);
        return -1;
    }
    memcpy(temporary, destination, length);
    memcpy(temporary + length, ".XXXXXX", sizeof ".XXXXXX");
    int fd = mkstemp(temporary);
    FILE *output = fd < 0 ? NULL : fdopen(fd, "w");
    if (!output) {
        if (fd >= 0) {
            close(fd);
            unlink(temporary);
        }
        free(temporary);
        gate_store_free(&next);
        return -1;
    }
    int failed = 0;
    for (size_t i = 0; i < next.count; ++i)
        if (fprintf(output, "%s\n", next.items[i].barcode) < 0) {
            failed = 1;
            break;
        }
    if (fflush(output) != 0 || fsync(fd) != 0)
        failed = 1;
    if (fclose(output) != 0)
        failed = 1;
    if (!failed && rename(temporary, destination) != 0)
        failed = 1;
    if (failed)
        (void)unlink(temporary);
    free(temporary);
    gate_store_free(&next);
    return failed ? -1 : 0;
}

static void on_signal(int signal_number) {
    int saved_errno = errno;
    if (signal_number == SIGTERM || signal_number == SIGINT)
        stop_requested = 1;
    if (signal_number == SIGHUP)
        reload_requested = 1;
    if (signal_number == SIGCHLD)
        child_changed = 1;
    if (wake_fd >= 0) {
        char byte = 'x';
        ssize_t ignored = write(wake_fd, &byte, 1);
        (void)ignored;
    }
    errno = saved_errno;
}

static int install_signals(void) {
    struct sigaction action = {0};
    action.sa_handler = on_signal;
    if (sigemptyset(&action.sa_mask) != 0)
        return -1;
    if (sigaction(SIGTERM, &action, NULL) != 0 || sigaction(SIGINT, &action, NULL) != 0 ||
        sigaction(SIGHUP, &action, NULL) != 0 || sigaction(SIGCHLD, &action, NULL) != 0)
        return -1;
    return signal(SIGPIPE, SIG_IGN) == SIG_ERR ? -1 : 0;
}

static int send_record(int fd, const char *barcode, size_t size) {
    unsigned char record[GATE_BARCODE_MAX + 2];
    record[0] = (unsigned char)(size >> 8);
    record[1] = (unsigned char)size;
    memcpy(record + 2, barcode, size);
    size_t total = size + 2;
    for (;;) {
        ssize_t written = write(fd, record, total);
        if (written == (ssize_t)total)
            return 0;
        if (written < 0 && errno == EINTR)
            continue;
        return -1;
    }
}

static int reader(const char *scanner_text, const char *gate_id) {
    device_spec spec;
    if (device_parse_scanner(scanner_text, &spec) != 0)
        return 2;
    int wake[2];
    if (pipe2(wake, O_NONBLOCK | O_CLOEXEC) != 0)
        return 1;
    wake_fd = wake[1];
    if (install_signals() != 0) {
        close(wake[0]);
        close(wake[1]);
        return 1;
    }
    device_scanner scanner;
    if (device_scanner_open(&scanner, &spec, gate_id) != 0) {
        gate_log_errno("scanner");
        close(wake[0]);
        close(wake[1]);
        return 1;
    }
    device_scanner_set_wake_fd(&scanner, wake[0]);
    int status = 0;
    while (!stop_requested) {
        char barcode[GATE_BARCODE_MAX + 1] = {0};
        int result = device_scanner_next(&scanner, barcode, sizeof barcode, 100);
        if (result == -1)
            break;
        if (result == -2) {
            gate_log_errno("scanner_read");
            status = 1;
            break;
        }
        if (result == 1 && send_record(STDOUT_FILENO, barcode, strlen(barcode)) != 0) {
            status = 1;
            break;
        }
    }
    device_scanner_close(&scanner);
    close(wake[0]);
    close(wake[1]);
    wake_fd = -1;
    return status;
}

static int read_full(int fd, void *buffer, size_t size) {
    unsigned char *out = buffer;
    size_t offset = 0;
    while (offset < size) {
        ssize_t n = read(fd, out + offset, size - offset);
        if (n == 0)
            return offset == 0 ? 0 : -1;
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        offset += (size_t)n;
    }
    return 1;
}

static int barcode_valid(const char *barcode) {
    if (strlen(barcode) != 15 || strncmp(barcode, "GP-", 3) != 0)
        return 0;
    for (size_t i = 3; i < 15; ++i)
        if (barcode[i] < '0' || barcode[i] > '9')
            return 0;
    return 1;
}

static int process_record(int fd, gate_store *store, gate_mapped *mapped, FILE *log,
                          device_outputs *outputs, hub_endpoint *hub, const char *gate_id,
                          const char *offline_path, unsigned hold_ms, const gated_keys *keys,
                          const char *event_id) {
    unsigned char header[2];
    int result = read_full(fd, header, sizeof header);
    if (result <= 0)
        return result;
    size_t size = (size_t)header[0] * 256 + header[1];
    if (size > GATE_BARCODE_MAX)
        return -1;
    char barcode[GATE_BARCODE_MAX + 1] = {0};
    if (size && read_full(fd, barcode, size) != 1)
        return -1;
    barcode[size] = '\0';
    int valid = 0;
    const char *reason = "malformed";
    gate_ticket_fields fields;
    if (keys->count) {
        if (gate_ticket_parse(barcode, size, &fields) == 0) {
            if (gate_ticket_verify(barcode, size, keys->keys, keys->count, &fields) != 0)
                reason = "signature_invalid";
            else if (strcmp(fields.event_id, event_id) != 0)
                reason = "event_mismatch";
            else
                valid = 1;
        }
    } else {
        valid = barcode_valid(barcode);
    }
    if (valid)
        reason = "not_in_list";
    gate_ticket *ticket = valid && !mapped->map ? gate_store_find(store, barcode) : NULL;
    int known = valid && (mapped->map ? gate_mapped_contains(mapped, barcode) : ticket != NULL);
    int accepted = 0;
    int offline_admission = 0;
    if (known) {
        reason = "already_used";
        if (hub) {
            int remote = hub_scan(hub, barcode);
            if (remote >= 0) {
                hub_log_link(hub, 1);
                if (device_outputs_network(outputs, 1) != 0)
                    return -1;
                accepted = remote;
                reason = "hub_rejected";
                if (mapped->map)
                    (void)gate_mapped_use(mapped, barcode);
                else
                    ticket->used = true;
            } else {
                hub_log_link(hub, 0);
                if (device_outputs_network(outputs, 0) != 0)
                    return -1;
                accepted =
                    mapped->map ? gate_mapped_use(mapped, barcode) : gate_store_use(store, barcode);
                offline_admission = accepted;
            }
        } else
            accepted =
                mapped->map ? gate_mapped_use(mapped, barcode) : gate_store_use(store, barcode);
    }
    char field[80];
    gate_ticket_log_field(field, sizeof field, barcode, size);
    if (log) {
        const char *decision = accepted ? "ACCEPT" : "REJECT";
        int written = !keys->count ? fprintf(log, "barcode=%s result=%s\n", barcode, decision)
                                   : fprintf(log, "%s result=%s\n", field, decision);
        if (written < 0)
            return -1;
    }
    if (offline_admission && offline_record(offline_path, gate_id, barcode, hub) != 0) {
        gate_log_errno("offline_record");
        return -1;
    }
    int output_result = device_outputs_decide(outputs, accepted, hold_ms);
    /* Diagnostics must not delay the relay or decision LED. */
    if (!accepted)
        gate_log("INFO", "scan", "gate=%s %s result=REJECT reason=%s", gate_id, field, reason);
    return output_result == 0 ? 1 : -1;
}

/* EOF on the close-on-exec pipe confirms that exec replaced the child image. */
static pid_t start_reader(const char *program, const char *scanner_text, const char *gate_id,
                          device_outputs *outputs, int *read_fd) {
    int channel[2], exec_status[2];
    if (pipe2(channel, O_CLOEXEC) != 0)
        return -1;
    if (pipe2(exec_status, O_CLOEXEC) != 0) {
        close(channel[0]);
        close(channel[1]);
        return -1;
    }
    pid_t child = fork();
    if (child < 0) {
        close(channel[0]);
        close(channel[1]);
        close(exec_status[0]);
        close(exec_status[1]);
        return -1;
    }
    if (child == 0) {
        close(channel[0]);
        close(exec_status[0]);
        device_outputs_close(outputs);
        if (dup2(channel[1], STDOUT_FILENO) < 0)
            _exit(127);
        close(channel[1]);
        execl(program, program, "--reader", scanner_text, gate_id, (char *)NULL);
        int failure = errno;
        (void)write(exec_status[1], &failure, sizeof failure);
        _exit(127);
    }
    close(channel[1]);
    close(exec_status[1]);
    int failure = 0;
    int result = read_full(exec_status[0], &failure, sizeof failure);
    close(exec_status[0]);
    if (result != 0) {
        close(channel[0]);
        int ignored;
        while (waitpid(child, &ignored, 0) < 0 && errno == EINTR) {
        }
        errno = result == 1 ? failure : EIO;
        return -1;
    }
    *read_fd = channel[0];
    return child;
}

static void backoff(unsigned int failures) {
    struct timespec delay = {.tv_sec = 0, .tv_nsec = (long)(100000000U << (failures - 1))};
    while (nanosleep(&delay, &delay) < 0 && errno == EINTR)
        if (stop_requested)
            break;
}

static void usage(void) {
    (void)fprintf(stderr, "usage: gated [--scanner SPEC] [--outputs SPEC] [--gate-id ID] "
                          "[--hold-ms MS] [--hub HOST:PORT] [--arp-interface IF] TICKETS [LOG]\n");
}

static hub_endpoint hub;

/* Run on normal shutdown and on any startup error after loading the key. */
static void clear_mac_key(void) { sodium_memzero(hub.mac_key, sizeof hub.mac_key); }

static void clear_tls_context(void) {
    SSL_CTX_free(hub.tls_context);
    hub.tls_context = NULL;
}

int main(int argc, char **argv) {
    if (argc == 4 && strcmp(argv[1], "--reader") == 0)
        return reader(argv[2], argv[3]);
    const char *scanner_text = getenv("GATEPOST_SCANNER");
    const char *outputs_text = getenv("GATEPOST_OUTPUTS");
    const char *gate_id = getenv("GATEPOST_GATE_ID");
    const char *hold_text = getenv("GATEPOST_HOLD_MS");
    const char *hub_text = getenv("GATEPOST_HUB");
    const char *arp_interface = NULL;
    if (!scanner_text)
        scanner_text = "stdin";
    if (!outputs_text)
        outputs_text = "stdout";
    if (!gate_id)
        gate_id = "gate-1";
    const char *tickets = NULL, *log_path = NULL, *sync_mode = NULL;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--scanner") && i + 1 < argc)
            scanner_text = argv[++i];
        else if (!strcmp(argv[i], "--outputs") && i + 1 < argc)
            outputs_text = argv[++i];
        else if (!strcmp(argv[i], "--gate-id") && i + 1 < argc)
            gate_id = argv[++i];
        else if (!strcmp(argv[i], "--hold-ms") && i + 1 < argc)
            hold_text = argv[++i];
        else if (!strcmp(argv[i], "--hub") && i + 1 < argc)
            hub_text = argv[++i];
        else if (!strcmp(argv[i], "--arp-interface") && i + 1 < argc)
            arp_interface = argv[++i];
        else if (argv[i][0] != '-' && !tickets)
            tickets = argv[i];
        else if (argv[i][0] != '-' && !log_path)
            log_path = argv[i];
        else if (argv[i][0] != '-' && !sync_mode &&
                 (!strcmp(argv[i], "inline") || !strcmp(argv[i], "background")))
            sync_mode = argv[i];
        else {
            usage();
            return 2;
        }
    }
    if (!tickets) {
        usage();
        return 2;
    }
    const char *tls_server_name = gate_tls_server_name(getenv("GATEPOST_TLS_SERVER_NAME"));
    if (!tls_server_name) {
        gate_log("ERROR", "startup", "state=failed reason=invalid_tls_server_name");
        return 1;
    }
    size_t path_length = strlen(tickets);
    int binary = path_length >= 4 && strcmp(tickets + path_length - 4, ".gpb") == 0;
    const char *key_path = getenv("GATEPOST_PUBLIC_KEYS");
    const char *event_id = getenv("GATEPOST_EVENT_ID");
    gated_keys keys = {0};
    if (key_path) {
        if (binary) {
            gate_log("ERROR", "startup", "state=failed reason=signed_tickets_need_text_list");
            return 1;
        }
        if (!event_id) {
            gate_log("ERROR", "startup", "state=failed reason=missing_event_id");
            return 1;
        }
        if (!gate_ticket_field_length(event_id)) {
            gate_log("ERROR", "startup", "state=failed reason=invalid_event_id");
            return 1;
        }
        if (gated_keys_load(&keys, key_path) != 0) {
            gate_log("ERROR", "startup", "state=failed reason=invalid_public_keys");
            return 1;
        }
    }
    unsigned hold_ms = 2000;
    if (hold_text) {
        char *end = NULL;
        errno = 0;
        unsigned long parsed = strtoul(hold_text, &end, 10);
        if (errno || !end || *end || parsed == 0 || parsed > 60000) {
            usage();
            return 2;
        }
        hold_ms = (unsigned)parsed;
    }
    device_spec scanner_spec, output_spec;
    if (device_parse_scanner(scanner_text, &scanner_spec) != 0 ||
        device_parse_outputs(outputs_text, &output_spec) != 0) {
        usage();
        return 2;
    }
    if (hub_text && hub_parse(hub_text, &hub) != 0) {
        usage();
        return 2;
    }
    hub.server_name = tls_server_name;
    if (hub_text) {
        if (snprintf(hub.gate_id, sizeof hub.gate_id, "%s", gate_id) >= (int)sizeof hub.gate_id)
            return 2;
    }
    const char *mac_directory = getenv("GATEPOST_MAC_KEY_DIR");
    if (mac_directory) {
        if (atexit(clear_mac_key) != 0 ||
            gate_mac_key_load(mac_directory, "gate", gate_id, hub.mac_key) != 0) {
            clear_mac_key();
            gate_log("ERROR", "startup", "state=failed reason=invalid_mac_key");
            return 1;
        }
        hub.mac_enabled = 1;
    }
    gated_tls_files tls_files = {0};
    if (hub_text) {
        const char *reason = gated_tls_configure(&hub.tls_context, gate_id, &tls_files);
        if (reason) {
            gate_log("ERROR", "startup", "state=failed reason=%s", reason);
            return 1;
        }
        if (atexit(clear_tls_context) != 0) {
            clear_tls_context();
            return 1;
        }
        gate_log("INFO", "hub_transport", "gate=%s state=%s", gate_id,
                 hub.tls_context ? "tls" : "plaintext");
    }
    char ticket_url[512];
    char ticket_connect_to[512];
    gate_ticket_tls ticket_tls = {.files = &tls_files};
    const gate_ticket_tls *fetch_tls = hub.tls_context ? &ticket_tls : NULL;
    char offline_path[512];
    if (hub_text) {
        const char *configured_offline = getenv("GATEPOST_OFFLINE_FILE");
        int offline_length = snprintf(offline_path, sizeof offline_path, "%s",
                                      configured_offline ? configured_offline : tickets);
        if (offline_length < 0 || (size_t)offline_length >= sizeof offline_path)
            return 2;
        if (!configured_offline &&
            snprintf(offline_path, sizeof offline_path, "%s.%016llx.offline", tickets,
                     (unsigned long long)gate_id_hash(gate_id)) >= (int)sizeof offline_path)
            return 2;
        const char *configured_url = getenv("GATEPOST_TICKETS_URL");
        if (configured_url) {
#ifndef GATEPOST_TEST_BUILD
            if (strncasecmp(configured_url, "https://", 8) != 0 &&
                strncasecmp(configured_url, "file://", 7) != 0) {
                gate_log("ERROR", "startup", "state=failed reason=ticket_url_plaintext");
                return 1;
            }
#endif
            if (snprintf(ticket_url, sizeof ticket_url, "%s", configured_url) >=
                (int)sizeof ticket_url)
                return 2;
#ifdef GATEPOST_TEST_BUILD
            if (hub.tls_context && strncasecmp(configured_url, "http://", 7) == 0)
                gate_log("WARN", "ticket_source", "state=plaintext reason=url_override");
#endif
        } else if (hub.tls_context) {
            if (snprintf(ticket_url, sizeof ticket_url, "https://%s:8444/tickets",
                         hub.server_name) >= (int)sizeof ticket_url ||
                snprintf(ticket_connect_to, sizeof ticket_connect_to, "%s:8444:%s:8444",
                         hub.server_name, hub.host) >= (int)sizeof ticket_connect_to)
                return 2;
            ticket_tls.connect_to = ticket_connect_to;
        } else if (snprintf(ticket_url, sizeof ticket_url, "http://%s:8081/tickets", hub.host) >=
                   (int)sizeof ticket_url)
            return 2;
        (void)gate_fetch_tickets(ticket_url, tickets, fetch_tls);
    }
    if (hub_text && hub_start(&hub) != 0) {
        gate_log_errno("hub_resolver");
        return 1;
    }
    if (!sync_mode && log_path &&
        (!strcmp(log_path, "inline") || !strcmp(log_path, "background"))) {
        sync_mode = log_path;
        log_path = NULL;
    }
    int background = sync_mode && !strcmp(sync_mode, "background");
    gate_store store = {0};
    gate_mapped mapped = {0};
    if ((binary ? gate_mapped_open(&mapped, tickets, false) : gate_store_load(&store, tickets)) !=
        0) {
        gate_log_errno("tickets");
        if (hub_text)
            hub_stop(&hub);
        return 1;
    }
    FILE *log = log_path ? fopen(log_path, "a") : NULL;
    if (log_path && !log) {
        gate_log_errno("log");
        gate_store_free(&store);
        if (hub_text)
            hub_stop(&hub);
        return 1;
    }
    device_outputs outputs;
    if (device_outputs_open(&outputs, &output_spec, gate_id) != 0) {
        gate_log_errno("outputs");
        if (log)
            (void)fclose(log);
        gate_store_free(&store);
        if (hub_text)
            hub_stop(&hub);
        return 1;
    }
    if (hub_text && offline_restore(offline_path, &store, &mapped) != 0) {
        gate_log_errno("offline_restore");
        return 1;
    }
    char sync_path[] = "/tmp/gatepost-sync-XXXXXX";
    int sync_fd = mkstemp(sync_path);
    if (sync_fd < 0 || close(sync_fd) != 0) {
        gate_log_errno("sync_tempfile");
        return 1;
    }
    pid_t sync_pid = -1;
    int sync_pending = 0;
    int wake[2];
    if (pipe2(wake, O_NONBLOCK | O_CLOEXEC) != 0) {
        gate_log_errno("pipe");
        device_outputs_close(&outputs);
        if (log)
            (void)fclose(log);
        gate_store_free(&store);
        if (hub_text)
            hub_stop(&hub);
        return 1;
    }
    wake_fd = wake[1];
    if (install_signals() != 0) {
        gate_log_errno("signals");
        close(wake[0]);
        close(wake[1]);
        device_outputs_close(&outputs);
        if (log)
            (void)fclose(log);
        gate_store_free(&store);
        if (hub_text)
            hub_stop(&hub);
        return 1;
    }
    int watchdog_ms = 100;
#ifdef HAVE_SYSTEMD
    uint64_t watchdog_us = 0;
    if (sd_watchdog_enabled(0, &watchdog_us) > 0 && watchdog_us / 2000ULL < 100)
        watchdog_ms = (int)(watchdog_us / 2000ULL);
    if (watchdog_ms < 1)
        watchdog_ms = 1;
    struct timespec last_heartbeat;
    if (clock_gettime(CLOCK_MONOTONIC, &last_heartbeat) != 0) {
        gate_log_errno("clock_gettime");
        close(wake[0]);
        close(wake[1]);
        device_outputs_close(&outputs);
        if (log)
            (void)fclose(log);
        gate_store_free(&store);
        if (hub_text)
            hub_stop(&hub);
        return 1;
    }
    int ready_sent = 0;
#endif
    arp_watch watch = {.fd = -1};
    if (arp_interface) {
        if (arp_watch_open(&watch, arp_interface) != 0)
            gate_log("WARN", "address_watch", "interface=%s state=unavailable errno=%d",
                     arp_interface, errno);
        else
            gate_log("INFO", "address_watch", "interface=%s state=watching", arp_interface);
    }
    unsigned failures = 0;
    int done = 0, error = 0;
    time_t last_link_check = 0;
    time_t last_ticket_fetch = time(NULL);
    offline_cursor report_cursor = {0};
    long report_failed_offset = -1;
    int report_failed_reason = OFFLINE_UPLOAD_IDLE;
    while (!stop_requested && !done) {
        int stream = -1;
        const char *program = getenv("GATEPOST_READER_BINARY");
        if (!program)
            program = argv[0];
        pid_t child = start_reader(program, scanner_text, gate_id, &outputs, &stream);
        if (child < 0) {
            gate_log_errno("reader_exec");
            error = 1;
            break;
        }
#ifdef HAVE_SYSTEMD
        if (!ready_sent) {
            (void)sd_notify(0, "READY=1");
            ready_sent = 1;
        }
#endif
        int eof = 0, child_reaped = 0, child_status = 0;
        while (!eof) {
            struct pollfd fds[3] = {{.fd = stream, .events = POLLIN | POLLHUP},
                                    {.fd = wake[0], .events = POLLIN},
                                    {.fd = watch.fd, .events = POLLIN}};
            int ready = poll(fds, watch.fd >= 0 ? 3 : 2, watchdog_ms);
#ifdef HAVE_SYSTEMD
            struct timespec current;
            if (clock_gettime(CLOCK_MONOTONIC, &current) != 0) {
                error = 1;
                stop_requested = 1;
                break;
            }
            long elapsed_ms = (current.tv_sec - last_heartbeat.tv_sec) * 1000L +
                              (current.tv_nsec - last_heartbeat.tv_nsec) / 1000000L;
            if (elapsed_ms >= watchdog_ms) {
                (void)sd_notify(0, "WATCHDOG=1");
                last_heartbeat = current;
            }
#endif
            if (ready < 0 && errno == EINTR)
                continue;
            if (ready < 0) {
                gate_log_errno("poll");
                error = 1;
                stop_requested = 1;
                break;
            }
            if (fds[1].revents) {
                char bytes[64];
                (void)read(wake[0], bytes, sizeof bytes);
            }
            if (fds[2].revents & POLLIN)
                arp_watch_read(&watch);
            if (fds[2].revents & (POLLERR | POLLHUP | POLLNVAL))
                arp_watch_close(&watch);
            if (reload_requested) {
                reload_requested = 0;
                if (binary) {
                    gate_mapped next = {0};
                    if (gate_mapped_open_for_reload(&next, tickets, false, &mapped) != 0)
                        gate_log_errno("ticket_reload");
                    else {
                        gate_mapped_carry_used(&next, &mapped);
                        gate_mapped old = mapped;
                        mapped = next;
                        gate_mapped_close(&old);
                        gate_log("INFO", "ticket_reload", "state=complete count=%zu", mapped.count);
                    }
                } else if (!sync_mode) {
                    if (gate_store_load(&store, tickets) != 0)
                        gate_log_errno("ticket_reload");
                    else
                        gate_log("INFO", "ticket_reload", "state=complete count=%zu", store.count);
                } else if (background) {
                    if (sync_pid != -1)
                        sync_pending = 1;
                    else {
                        sync_pid = fork();
                        if (sync_pid == 0) {
                            if (setpriority(PRIO_PROCESS, 0, 10) != 0)
                                _exit(1);
                            gate_log("INFO", "ticket_sync", "state=child_started pid=%ld",
                                     (long)getpid());
                            _exit(sync_rewrite(tickets, sync_path) == 0 ? 0 : 1);
                        }
                        if (sync_pid < 0)
                            gate_log_errno("sync_fork");
                    }
                } else {
                    gate_log("INFO", "ticket_sync", "state=inline_started");
                    struct timespec start, rebuilt, installed;
                    if (clock_gettime(CLOCK_MONOTONIC, &start) != 0 ||
                        sync_rewrite(tickets, sync_path) != 0 ||
                        clock_gettime(CLOCK_MONOTONIC, &rebuilt) != 0 ||
                        gate_store_load(&store, sync_path) != 0 ||
                        clock_gettime(CLOCK_MONOTONIC, &installed) != 0)
                        gate_log_errno("ticket_sync");
                    else
                        gate_log("INFO", "ticket_sync",
                                 "state=inline_complete rebuild_us=%lld install_us=%lld",
                                 elapsed_us(start, rebuilt), elapsed_us(rebuilt, installed));
                }
                if (hub_text && offline_restore(offline_path, &store, &mapped) != 0)
                    gate_log_errno("offline_restore");
            }
            if (stop_requested)
                (void)kill(child, SIGTERM);
            if (fds[0].revents) {
                int result =
                    process_record(stream, &store, &mapped, log, &outputs, hub_text ? &hub : NULL,
                                   gate_id, offline_path, hold_ms, &keys, event_id);
                if (result == 0)
                    eof = 1;
                else if (result < 0) {
                    error = 1;
                    eof = 1;
                    (void)kill(child, SIGTERM);
                }
            }
            if (hub_text) {
                time_t now = time(NULL);
                if (now != (time_t)-1 && now - last_ticket_fetch >= 20) {
                    last_ticket_fetch = now;
                    if (gate_fetch_tickets(ticket_url, tickets, fetch_tls) == 1)
                        reload_requested = 1;
                }
                if (now != (time_t)-1 && now != last_link_check) {
                    last_link_check = now;
                    int connected = hub_link_check(&hub, gate_id);
                    if (connected) {
                        int upload = offline_upload_next(offline_path, &report_cursor, &hub);
                        if (upload == OFFLINE_UPLOAD_INVALID ||
                            upload == OFFLINE_UPLOAD_UNREADABLE ||
                            upload == OFFLINE_UPLOAD_REFUSED) {
                            if (upload != report_failed_reason ||
                                report_cursor.offset != report_failed_offset) {
                                if (upload == OFFLINE_UPLOAD_UNREADABLE) {
                                    char number[32];
                                    const char *name = journal_errno_name(errno, number);
                                    gate_log("ERROR", "offline_upload",
                                             "state=failed reason=journal_unreadable errno=%s "
                                             "offset=%ld",
                                             name, report_cursor.offset);
                                } else if (upload == OFFLINE_UPLOAD_REFUSED) {
                                    gate_log("ERROR", "offline_upload",
                                             "state=failed reason=hub_refused offset=%ld",
                                             report_cursor.offset);
                                } else {
                                    gate_log("ERROR", "offline_upload",
                                             "state=failed reason=invalid_line offset=%ld",
                                             report_cursor.offset);
                                }
                                report_failed_offset = report_cursor.offset;
                            }
                            report_failed_reason = upload;
                        } else
                            report_failed_reason = OFFLINE_UPLOAD_IDLE;
                    }
                    if (device_outputs_network(&outputs, connected) != 0) {
                        error = 1;
                        eof = 1;
                        (void)kill(child, SIGTERM);
                    }
                }
            }
            if (device_outputs_tick(&outputs) != 0) {
                error = 1;
                eof = 1;
                (void)kill(child, SIGTERM);
            }
            if (child_changed) {
                /* Clear first so a SIGCHLD during draining remains pending. */
                child_changed = 0;
                int status;
                pid_t reaped;
                while ((reaped = waitpid(-1, &status, WNOHANG)) > 0) {
                    if (reaped == child) {
                        child_reaped = 1;
                        child_status = status;
                    }
                    if (reaped == sync_pid) {
                        sync_pid = -1;
                        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
                            struct timespec start, installed;
                            if (clock_gettime(CLOCK_MONOTONIC, &start) != 0 ||
                                gate_store_load(&store, sync_path) != 0 ||
                                clock_gettime(CLOCK_MONOTONIC, &installed) != 0)
                                gate_log_errno("sync_install");
                            else
                                gate_log("INFO", "ticket_sync",
                                         "state=background_complete install_us=%lld",
                                         elapsed_us(start, installed));
                        } else
                            gate_log("ERROR", "ticket_sync", "state=failed");
                        if (sync_pending) {
                            sync_pending = 0;
                            reload_requested = 1;
                        }
                    }
                }
            }
        }
        close(stream);
        int status = child_status;
        pid_t waited = child;
        if (!child_reaped) {
            do {
                waited = waitpid(child, &status, 0);
            } while (waited < 0 && errno == EINTR);
        }
        if (waited < 0) {
            gate_log_errno("waitpid");
            error = 1;
            break;
        }
        if (stop_requested || error)
            break;
        if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
            done = 1;
        else if (++failures >= 3) {
            gate_log("ERROR", "reader", "state=restart_limit");
            error = 1;
        } else
            backoff(failures);
    }
#ifdef HAVE_SYSTEMD
    (void)sd_notify(0, "STOPPING=1");
#endif
    wake_fd = -1;
    arp_watch_close(&watch);
    close(wake[0]);
    close(wake[1]);
    if (hub_text)
        hub_stop(&hub);
    device_outputs_close(&outputs);
    if (log && fclose(log) != 0) {
        gate_log_errno("log_close");
        error = 1;
    }
    if (sync_pid > 0) {
        (void)kill(sync_pid, SIGTERM);
        (void)waitpid(sync_pid, NULL, 0);
    }
    if (unlink(sync_path) != 0)
        gate_log_errno("sync_unlink");
    gate_store_free(&store);
    gate_mapped_close(&mapped);
    return error || (!done && !stop_requested) ? 1 : 0;
}
