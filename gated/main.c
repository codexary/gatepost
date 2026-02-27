#include "tickets.h"
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: gated TICKETS\n"); return 2; }
    gate_store store = {0};
    if (gate_store_load(&store, argv[1]) != 0) { perror("tickets"); return 1; }
    char barcode[256];
    while (fgets(barcode, sizeof barcode, stdin)) {
        barcode[strcspn(barcode, "\r\n")] = '\0';
        puts(gate_store_use(&store, barcode) ? "ACCEPT" : "REJECT");
        fflush(stdout);
    }
    gate_store_free(&store);
    return ferror(stdin) ? 1 : 0;
}
