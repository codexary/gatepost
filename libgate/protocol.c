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
int gate_frame_feed(gate_frame_reader *reader, const unsigned char *bytes, size_t length,
                    size_t *consumed, gate_message *message) {
    if (!reader || (!bytes && length) || !consumed || !message)
        return -1;
    *consumed = 0;
    while (*consumed < length) {
        size_t target = GATE_WIRE_HEADER;
        if (reader->used >= GATE_WIRE_HEADER)
            target += read32(reader->bytes + 8);
        if (reader->used == target)
            break;
        size_t amount = target - reader->used;
        if (amount > length - *consumed)
            amount = length - *consumed;
        memcpy(reader->bytes + reader->used, bytes + *consumed, amount);
        reader->used += amount;
        *consumed += amount;
        if (reader->used >= 4 && memcmp(reader->bytes, "GTP1", 4) != 0) {
            reader->used = 0;
            return -1;
        }
        if (reader->used >= GATE_WIRE_HEADER) {
            if (reader->bytes[6] || reader->bytes[7] || read32(reader->bytes + 8) > GATE_WIRE_MAX) {
                reader->used = 0;
                return -1;
            }
        }
    }
    if (reader->used < GATE_WIRE_HEADER)
        return 0;
    uint32_t size = read32(reader->bytes + 8);
    if (reader->used < GATE_WIRE_HEADER + size)
        return 0;
    if (reader->bytes[4] != GATE_WIRE_VERSION && reader->bytes[4] != 1) {
        reader->used = 0;
        return -2;
    }
    message->version = reader->bytes[4];
    message->type = reader->bytes[5];
    message->length = (uint16_t)size;
    message->request_id = read32(reader->bytes + 12);
    memcpy(message->payload, reader->bytes + GATE_WIRE_HEADER, size);
    reader->used = 0;
    return 1;
}
