#ifndef GATED_OFFLINE_H
#define GATED_OFFLINE_H
#include "hub.h"
#include "mapped.h"
#include "tickets.h"
#include <stdio.h>
int offline_record(const char *path, const char *gate_id, const char *barcode,
                   const hub_endpoint *hub);
int offline_restore(const char *path, gate_store *store, gate_mapped *mapped);
int offline_upload_next(const char *path, long *offset, hub_endpoint *hub);
#endif
