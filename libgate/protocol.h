#ifndef GATE_PROTOCOL_H
#define GATE_PROTOCOL_H
#include <stddef.h>
#include <stdint.h>

enum { GATE_WIRE_HEADER = 16, GATE_WIRE_MAX = 4096, GATE_WIRE_VERSION = 2 };
enum gate_message_type {
    GATE_LOOKUP = 1,
    GATE_LOOKUP_REPLY = 2,
    GATE_SCAN = 3,
    GATE_SCAN_REPLY = 4,
    GATE_CONFIG = 5,
    GATE_CONFIG_REPLY = 6,
    GATE_HELLO = 7,
    GATE_HELLO_REPLY = 8,
    GATE_REPORT = 9,
    GATE_REPORT_REPLY = 10,
    GATE_ERROR = 127
};
typedef struct {
    uint8_t version;
    uint8_t type;
    uint32_t request_id;
    uint16_t length;
    unsigned char payload[GATE_WIRE_MAX];
} gate_message;
typedef struct {
    unsigned char bytes[GATE_WIRE_HEADER + GATE_WIRE_MAX];
    size_t used;
} gate_frame_reader;

int gate_frame_encode(const gate_message *message, unsigned char *out, size_t capacity,
                      size_t *written);
/* 1: message, 0: need more bytes, -1: malformed, -2: unsupported version. */
int gate_frame_feed(gate_frame_reader *reader, const unsigned char *bytes, size_t length,
                    size_t *consumed, gate_message *message);
#endif
