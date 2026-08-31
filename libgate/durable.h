#ifndef GATE_DURABLE_H
#define GATE_DURABLE_H
/* Sync the directory that holds path, so a new or renamed entry survives a power loss.
   Returns 0, or -1 with errno set. */
int gate_sync_parent(const char *path);
#endif
