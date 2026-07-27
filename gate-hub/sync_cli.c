#include "sync.h"
#include <stdio.h>
int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: hub-sync URL OUTPUT\n");
        return 2;
    }
    return hub_sync_once(argv[1], argv[2]) == 0 ? 0 : 1;
}
