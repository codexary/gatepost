#include "sync.h"
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv) {
    const char *connect_to = NULL;
    int first = 1;
    if (argc > 1 && strcmp(argv[1], "--connect-to") == 0) {
        if (argc > 2)
            connect_to = argv[2];
        first = 3;
    }
    if ((first == 3 && !connect_to) || argc != first + 2) {
        fprintf(stderr,
                "usage: hub-sync [--connect-to HOST:PORT:CONNECT-HOST:CONNECT-PORT] URL OUTPUT\n");
        return 2;
    }
    hub_sync_failure failure;
    return hub_sync_once(argv[first], argv[first + 1], connect_to, &failure) == 0 ? 0 : 1;
}
