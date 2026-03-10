#include "device.h"
#include "tickets.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void usage(void) {
    (void)fprintf(stderr, "usage: gated [--scanner SPEC] [--outputs SPEC] [--gate-id ID] "
                          "[--hold-ms MS] TICKETS [LOG]\n");
}
int main(int argc, char **argv) {
    const char *scanner_text = getenv("GATEPOST_SCANNER");
    const char *outputs_text = getenv("GATEPOST_OUTPUTS");
    const char *gate_id = getenv("GATEPOST_GATE_ID");
    if (!scanner_text)
        scanner_text = "stdin";
    if (!outputs_text)
        outputs_text = "stdout";
    if (!gate_id)
        gate_id = "gate-1";
    unsigned hold_ms = 2000;
    const char *hold_text = getenv("GATEPOST_HOLD_MS");
    const char *tickets = NULL;
    const char *log_path = NULL;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--scanner") && i + 1 < argc)
            scanner_text = argv[++i];
        else if (!strcmp(argv[i], "--outputs") && i + 1 < argc)
            outputs_text = argv[++i];
        else if (!strcmp(argv[i], "--gate-id") && i + 1 < argc)
            gate_id = argv[++i];
        else if (!strcmp(argv[i], "--hold-ms") && i + 1 < argc)
            hold_text = argv[++i];
        else if (argv[i][0] != '-' && !tickets)
            tickets = argv[i];
        else if (argv[i][0] != '-' && !log_path)
            log_path = argv[i];
        else {
            usage();
            return 2;
        }
    }
    if (hold_text) {
        char *end = NULL;
        errno = 0;
        unsigned long value = strtoul(hold_text, &end, 10);
        if (errno || !end || *end || value == 0 || value > 60000) {
            fprintf(stderr, "invalid hold time\n");
            return 2;
        }
        hold_ms = (unsigned)value;
    }
    if (!tickets) {
        usage();
        return 2;
    }
    device_spec scanner_spec, outputs_spec;
    if (device_parse_scanner(scanner_text, &scanner_spec) != 0 ||
        device_parse_outputs(outputs_text, &outputs_spec) != 0) {
        fprintf(stderr, "invalid device specification\n");
        return 2;
    }
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return 1;
    }
    gate_store store = {0};
    if (gate_store_load(&store, tickets) != 0) {
        perror("tickets");
        return 1;
    }
    FILE *log = log_path ? fopen(log_path, "a") : NULL;
    if (log_path && !log) {
        perror("log open");
        gate_store_free(&store);
        return 1;
    }
    device_scanner scanner;
    device_outputs outputs;
    if (device_scanner_open(&scanner, &scanner_spec, gate_id) != 0) {
        perror("scanner");
        if (log)
            (void)fclose(log);
        gate_store_free(&store);
        return 1;
    }
    if (device_outputs_open(&outputs, &outputs_spec, gate_id) != 0) {
        perror("outputs");
        device_scanner_close(&scanner);
        if (log)
            (void)fclose(log);
        gate_store_free(&store);
        return 1;
    }
    int status = 0;
    for (;;) {
        char barcode[GATE_BARCODE_MAX + 1];
        int result = device_scanner_next(&scanner, barcode, sizeof barcode, 100);
        if (result == -1)
            break;
        if (result == -2) {
            status = 1;
            break;
        }
        if (result == 1) {
            int accepted = barcode[0] && gate_store_use(&store, barcode);
            const char *decision = accepted ? "ACCEPT" : "REJECT";
            if (log && fprintf(log, "barcode=%s result=%s\n", barcode, decision) < 0) {
                perror("log write");
                status = 1;
                break;
            }
            if (device_outputs_decide(&outputs, accepted, hold_ms) != 0) {
                status = 1;
                break;
            }
        }
        if (device_outputs_tick(&outputs) != 0) {
            status = 1;
            break;
        }
    }
    device_scanner_close(&scanner);
    device_outputs_close(&outputs);
    if (log && fclose(log) != 0) {
        perror("log close");
        status = 1;
    }
    gate_store_free(&store);
    return status;
}
