/* A stand-in for the data centre's issuing system, used by the tests and the lab.
   Real barcodes are issued by the data centre; its secret key never leaves it. */
#define _POSIX_C_SOURCE 200809L
#include "ticket_signature.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int write_key(const char *path, const unsigned char *key, size_t length, mode_t mode) {
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, mode);
    if (fd < 0)
        return -1;
    FILE *file = fdopen(fd, "w");
    int failed = 0;
    if (!file) {
        failed = 1;
        if (close(fd) != 0)
            perror("close key file");
    } else {
        char hex[crypto_sign_SECRETKEYBYTES * 2 + 1];
        sodium_bin2hex(hex, sizeof hex, key, length);
        if (fchmod(fd, mode) != 0 || fprintf(file, "%s\n", hex) < 0)
            failed = 1;
        sodium_memzero(hex, sizeof hex);
        if (fclose(file) != 0)
            failed = 1;
    }
    if (failed && unlink(path) != 0)
        perror("remove incomplete key file");
    return failed ? -1 : 0;
}

static int keygen(const char *public_path, const char *secret_path) {
    unsigned char public_key[crypto_sign_PUBLICKEYBYTES];
    unsigned char secret_key[crypto_sign_SECRETKEYBYTES];
    int failed = crypto_sign_keypair(public_key, secret_key) != 0;
    if (!failed) {
        failed = write_key(public_path, public_key, sizeof public_key, 0644) != 0;
        if (!failed && write_key(secret_path, secret_key, sizeof secret_key, 0600) != 0) {
            failed = 1;
            if (unlink(public_path) != 0)
                perror("remove unpaired public key");
        }
    }
    sodium_memzero(secret_key, sizeof secret_key);
    if (failed)
        fprintf(stderr, "cannot create key pair; both paths must be new writable files\n");
    return failed;
}

static int read_secret(const char *path, unsigned char *key) {
    FILE *file = fopen(path, "rb");
    if (!file)
        return -1;
    char hex[crypto_sign_SECRETKEYBYTES * 2 + 1];
    size_t length = fread(hex, 1, sizeof hex, file);
    int extra = fgetc(file);
    int failed =
        ferror(file) || length != sizeof hex || extra != EOF || hex[sizeof hex - 1] != '\n';
    if (fclose(file) != 0)
        failed = 1;
    if (!failed &&
        sodium_hex2bin(key, crypto_sign_SECRETKEYBYTES, hex, sizeof hex - 1, NULL, NULL, NULL) != 0)
        failed = 1;
    sodium_memzero(hex, sizeof hex);
    return failed ? -1 : 0;
}

static int sign_rows(FILE *file, const unsigned char *key, const char *key_id) {
    char barcode[GATE_SIGNED_BARCODE_MAX + 1];
    size_t written;
    /* Validate the key id even when the CSV contains no rows. */
    if (gate_ticket_sign(key_id, "a", "a", "a", key, barcode, sizeof barcode, &written) != 0)
        return -1;
    for (;;) {
        char row[3 * GATE_TICKET_FIELD_MAX + 3];
        size_t length = 0;
        int c;
        while ((c = fgetc(file)) != EOF && c != '\n') {
            if (c == 0 || length == sizeof row - 1)
                return -1;
            row[length++] = (char)c;
        }
        if (ferror(file))
            return -1;
        if (c == EOF && length == 0)
            return 0;
        row[length] = '\0';
        char *ticket = strchr(row, ',');
        if (!ticket)
            return -1;
        *ticket++ = '\0';
        char *seat = strchr(ticket, ',');
        if (!seat)
            return -1;
        *seat++ = '\0';
        if (gate_ticket_sign(key_id, row, ticket, seat, key, barcode, sizeof barcode, &written) !=
                0 ||
            puts(barcode) == EOF)
            return -1;
    }
}

static int sign_csv(const char *secret_path, const char *key_id, const char *csv_path) {
    unsigned char key[crypto_sign_SECRETKEYBYTES] = {0};
    int failed = read_secret(secret_path, key) != 0;
    if (!failed) {
        FILE *file = fopen(csv_path, "rb");
        if (!file) {
            failed = 1;
        } else {
            failed = sign_rows(file, key, key_id) != 0;
            if (fclose(file) != 0)
                failed = 1;
        }
    }
    sodium_memzero(key, sizeof key);
    if (fflush(stdout) != 0)
        failed = 1;
    if (failed)
        fprintf(stderr, "cannot sign CSV: check the key file, fields and input/output\n");
    return failed;
}

int main(int argc, char **argv) {
    if (sodium_init() < 0) {
        fprintf(stderr, "cannot initialize libsodium\n");
        return 1;
    }
    if (argc == 4 && strcmp(argv[1], "keygen") == 0)
        return keygen(argv[2], argv[3]);
    if (argc == 5 && strcmp(argv[1], "sign") == 0)
        return sign_csv(argv[2], argv[3], argv[4]);
    fprintf(stderr,
            "usage: ticket_sign keygen PUBLIC SECRET\n"
            "       ticket_sign sign SECRET KEY_ID CSV\n"
            "A stand-in for the data centre's issuing system, used by the tests and the lab.\n"
            "Real barcodes are issued by the data centre; its secret key never leaves it.\n"
            "CSV rows: event,ticket,seat (no header).\n");
    return 2;
}
