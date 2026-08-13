#ifndef GATE_PROTOCOL_IO_H
#define GATE_PROTOCOL_IO_H
#include "protocol.h"
/* A timeout is in milliseconds; zero means no retry. */
int gate_send_message(int fd, const gate_message *message, int timeout_ms);
int gate_recv_message(int fd, gate_frame_reader *reader, gate_message *message, int timeout_ms);
int gate_rpc(int fd, gate_frame_reader *reader, const gate_message *request, gate_message *response,
             int timeout_ms, unsigned retries);
#endif
