#define _POSIX_C_SOURCE 200809L
#include "durable.h"
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int gate_sync_parent(const char *path) {
    const char *slash = strrchr(path, '/');
    char *parent = !slash          ? strdup(".")
                   : slash == path ? strdup("/")
                                   : strndup(path, (size_t)(slash - path));
    if (!parent)
        return -1;
    int directory = open(parent, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    free(parent);
    if (directory < 0)
        return -1;
    int failed = fsync(directory) != 0;
    if (close(directory) != 0)
        failed = 1;
    return failed ? -1 : 0;
}
