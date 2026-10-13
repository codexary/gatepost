#ifndef GATEPOST_DEVICE_H
#define GATEPOST_DEVICE_H

#include "tickets.h"
#include <stddef.h>
#include <stdint.h>

typedef enum {
    DEVICE_STDIN,
    DEVICE_TTY,
    DEVICE_SIM_SCANNER,
    DEVICE_STDOUT,
    DEVICE_GPIO,
    DEVICE_SIM_OUTPUTS
} device_kind;
typedef struct {
    device_kind kind;
    char host[128];
    char path[256];
    uint16_t port;
} device_spec;
typedef struct {
    device_spec spec;
    int fd;
    int wake_fd;
    char gate_id[64];
    long long retry_at_ms;
    /* SCAN prefix and barcode, plus NUL (or LF on the wire). */
    char line[GATE_BARCODE_MAX + sizeof "SCAN "];
    size_t used;
    int overflow;
} device_scanner;
typedef struct {
    device_spec spec;
    int fd;
    char gate_id[64];
    long long retry_at_ms;
    long long light_off_at_ms;
    int net_led;
    char incoming[257];
    size_t incoming_used;
    int incoming_overflow;
    void *chip;
    void *green;
    void *red;
    void *relay;
    void *net;
} device_outputs;

int device_parse_scanner(const char *text, device_spec *out);
int device_parse_outputs(const char *text, device_spec *out);
int device_scanner_open(device_scanner *scanner, const device_spec *spec, const char *gate_id);
void device_scanner_set_wake_fd(device_scanner *scanner, int fd);
/* 1 is a complete scan, 0 is a timeout, -1 is EOF, -2 is a device error. */
int device_scanner_next(device_scanner *scanner, char *barcode, size_t capacity, int timeout_ms);
void device_scanner_close(device_scanner *scanner);
int device_outputs_open(device_outputs *outputs, const device_spec *spec, const char *gate_id);
int device_outputs_decide(device_outputs *outputs, int accepted, unsigned hold_ms);
int device_outputs_network(device_outputs *outputs, int connected);
int device_outputs_tick(device_outputs *outputs);
void device_outputs_close(device_outputs *outputs);

#endif
