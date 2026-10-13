#ifndef GATE_REPORT_H
#define GATE_REPORT_H
#include "tickets.h"

/* Scan ID, gate ID, barcode, two spaces, LF and NUL. */
enum { GATE_REPORT_LINE_SIZE = 32 + 63 + GATE_BARCODE_MAX + 4 };
#define GATE_REPORT_STRINGIFY_INNER(value) #value
#define GATE_REPORT_STRINGIFY(value) GATE_REPORT_STRINGIFY_INNER(value)
#define GATE_REPORT_FIELDS "%32s %63s %" GATE_REPORT_STRINGIFY(GATE_BARCODE_MAX) "s %c"
#endif
