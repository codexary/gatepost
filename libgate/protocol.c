#include "protocol.h"
#include <string.h>

static uint32_t read32(const unsigned char *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static void write32(unsigned char *p, uint32_t value) {
    p[0] = (unsigned char)(value >> 24);
    p[1] = (unsigned char)(value >> 16);
    p[2] = (unsigned char)(value >> 8);
    p[3] = (unsigned char)value;
}
int gate_frame_encode(const gate_message *message, unsigned char *out, size_t capacity,
                      size_t *written) {
    if (!message || !out || !written || message->length > GATE_WIRE_MAX ||
        capacity < (size_t)GATE_WIRE_HEADER + message->length)
        return -1;
    memcpy(out, "GTP1", 4);
    out[4] = message->version;
    out[5] = message->type;
    out[6] = out[7] = 0;
    write32(out + 8, message->length);
    write32(out + 12, message->request_id);
    memcpy(out + GATE_WIRE_HEADER, message->payload, message->length);
    *written = GATE_WIRE_HEADER + message->length;
    return 0;
}
/* Assumes one recv returns one whole frame. */
int gate_frame_feed(gate_frame_reader *reader, const unsigned char *bytes, size_t length,
                    size_t *consumed, gate_message *message) {
    (void)reader;
    if (!bytes || !consumed || !message)
        return -1;
    *consumed = length;
    if (length < GATE_WIRE_HEADER || memcmp(bytes, "GTP1", 4) != 0)
        return -1;
    uint32_t size = read32(bytes + 8);
    if (size > GATE_WIRE_MAX || length != GATE_WIRE_HEADER + size)
        return -1;
    if (bytes[4] != GATE_WIRE_VERSION && bytes[4] != 1)
        return -2;
    message->version = bytes[4];
    message->type = bytes[5];
    message->length = (uint16_t)size;
    message->request_id = read32(bytes + 12);
    memcpy(message->payload, bytes + GATE_WIRE_HEADER, size);
    return 1;
}
