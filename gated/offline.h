#ifndef GATED_OFFLINE_H
#define GATED_OFFLINE_H
#include "hub.h"
#include "mapped.h"
#include "tickets.h"
#include <stdio.h>
#include <sys/types.h>
int offline_record(const char *path, const char *gate_id, const char *barcode,
                   const hub_endpoint *hub);
int offline_restore(const char *path, gate_store *store, gate_mapped *mapped);
/* Zero-initialize on startup; this cursor is never persisted. */
typedef struct {
    long offset;
    dev_t device;
    ino_t inode;
    int identity_known;
} offline_cursor;
enum {
    OFFLINE_UPLOAD_REFUSED = -4,
    OFFLINE_UPLOAD_UNREADABLE = -3,
    OFFLINE_UPLOAD_SEND_FAILED = -2,
    OFFLINE_UPLOAD_INVALID = -1,
    OFFLINE_UPLOAD_IDLE = 0,
    OFFLINE_UPLOAD_SENT = 1
};
/* Check the opened journal's identity/size and rewind if replaced/shorter.
   SENT advances the cursor; IDLE means absent/EOF. INVALID is a parse failure;
   UNREADABLE leaves the file operation's errno for the caller (including seek,
   read and close failures). REFUSED means the hub answered GATE_ERROR;
   SEND_FAILED means no usable reply (connect, send, receive or deadline failure).
   Neither advances the cursor; both leave the record pending for a retry. */
int offline_upload_next(const char *path, offline_cursor *cursor, hub_endpoint *hub);
#endif
