#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include "unity.h"
#include <errno.h>
#include <fcntl.h>
#include <sodium.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *tool;
static char directory[64];
static int parent = -1;

void setUp(void) {
    TEST_ASSERT(sodium_init() >= 0);
    parent = open(".", O_RDONLY);
    TEST_ASSERT(parent >= 0);
    strcpy(directory, "ticket-sign-test-XXXXXX");
    TEST_ASSERT_NOT_NULL(mkdtemp(directory));
    TEST_ASSERT_EQUAL_INT(0, chdir(directory));
}

void tearDown(void) {
    const char *paths[] = {"public", "secret", "other", "tickets.csv", "barcodes"};
    for (size_t i = 0; i < sizeof paths / sizeof paths[0]; ++i)
        TEST_ASSERT(unlink(paths[i]) == 0 || errno == ENOENT);
    TEST_ASSERT_EQUAL_INT(0, fchdir(parent));
    TEST_ASSERT_EQUAL_INT(0, close(parent));
    parent = -1;
    TEST_ASSERT_EQUAL_INT(0, rmdir(directory));
}

static int run_tool(char *const arguments[]) {
    pid_t child = fork();
    TEST_ASSERT(child >= 0);
    if (child == 0) {
        int output = open("barcodes", O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (output < 0 || dup2(output, STDOUT_FILENO) < 0)
            _exit(126);
        if (close(output) != 0 || close(parent) != 0)
            _exit(126);
        execv(tool, arguments);
        _exit(127);
    }
    int status;
    pid_t waited;
    do {
        waited = waitpid(child, &status, 0);
    } while (waited < 0 && errno == EINTR);
    TEST_ASSERT_EQUAL_INT(child, waited);
    TEST_ASSERT(WIFEXITED(status));
    return WEXITSTATUS(status);
}

static void make_keys(void) {
    char *arguments[] = {"ticket_sign", "keygen", "public", "secret", NULL};
    TEST_ASSERT_EQUAL_INT(0, run_tool(arguments));
}

static void write_csv(const char *data, size_t length) {
    FILE *file = fopen("tickets.csv", "wb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_UINT(length, fwrite(data, 1, length, file));
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
}

static size_t read_file(const char *path, unsigned char *buffer, size_t capacity) {
    FILE *file = fopen(path, "rb");
    TEST_ASSERT_NOT_NULL(file);
    size_t length = fread(buffer, 1, capacity, file);
    TEST_ASSERT_FALSE(ferror(file));
    TEST_ASSERT_EQUAL_INT(EOF, fgetc(file));
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
    return length;
}

static void two_row_round_trip(void) {
    make_keys();
    struct stat info;
    TEST_ASSERT_EQUAL_INT(0, stat("secret", &info));
    TEST_ASSERT_EQUAL_UINT(0600, info.st_mode & 0777);
    unsigned char public_hex[65], public_key[crypto_sign_PUBLICKEYBYTES];
    TEST_ASSERT_EQUAL_UINT(65, read_file("public", public_hex, sizeof public_hex));
    TEST_ASSERT_EQUAL_CHAR('\n', public_hex[64]);
    TEST_ASSERT_EQUAL_INT(0, sodium_hex2bin(public_key, sizeof public_key, (const char *)public_hex,
                                            64, NULL, NULL, NULL));
    const char csv[] = "Event-1,Ticket-1,A-1\nEvent-1,Ticket-2,B-2";
    write_csv(csv, sizeof csv - 1);
    char *arguments[] = {"ticket_sign", "sign", "secret", "Key-1", "tickets.csv", NULL};
    TEST_ASSERT_EQUAL_INT(0, run_tool(arguments));
    FILE *file = fopen("barcodes", "rb");
    TEST_ASSERT_NOT_NULL(file);
    const char *messages[] = {"GP1|Key-1|Event-1|Ticket-1|A-1", "GP1|Key-1|Event-1|Ticket-2|B-2"};
    for (size_t i = 0; i < 2; ++i) {
        char barcode[390];
        TEST_ASSERT_NOT_NULL(fgets(barcode, sizeof barcode, file));
        size_t length = strlen(messages[i]);
        TEST_ASSERT_EQUAL_UINT(length + 1 + 128 + 1, strlen(barcode));
        TEST_ASSERT_EQUAL_MEMORY(messages[i], barcode, length);
        TEST_ASSERT_EQUAL_CHAR('|', barcode[length]);
        TEST_ASSERT_EQUAL_CHAR('\n', barcode[length + 1 + 128]);
        unsigned char signature[crypto_sign_BYTES];
        TEST_ASSERT_EQUAL_INT(0, sodium_hex2bin(signature, sizeof signature, barcode + length + 1,
                                                128, NULL, NULL, NULL));
        TEST_ASSERT_EQUAL_INT(0,
                              crypto_sign_verify_detached(signature, (const unsigned char *)barcode,
                                                          length, public_key));
    }
    TEST_ASSERT_EQUAL_INT(EOF, fgetc(file));
    TEST_ASSERT_FALSE(ferror(file));
    TEST_ASSERT_EQUAL_INT(0, fclose(file));
}

static void existing_keys_are_preserved(void) {
    make_keys();
    unsigned char before[129], after[129];
    size_t length = read_file("secret", before, sizeof before);
    TEST_ASSERT_EQUAL_UINT(129, length);
    char *existing_public[] = {"ticket_sign", "keygen", "public", "other", NULL};
    TEST_ASSERT_EQUAL_INT(1, run_tool(existing_public));
    TEST_ASSERT(access("other", F_OK) != 0 && errno == ENOENT);
    char *existing_secret[] = {"ticket_sign", "keygen", "other", "secret", NULL};
    TEST_ASSERT_EQUAL_INT(1, run_tool(existing_secret));
    TEST_ASSERT(access("other", F_OK) != 0 && errno == ENOENT);
    TEST_ASSERT_EQUAL_UINT(length, read_file("secret", after, sizeof after));
    /* Never include secret key bytes in test failure diagnostics. */
    TEST_ASSERT_EQUAL_INT(0, sodium_memcmp(before, after, length));
    sodium_memzero(before, sizeof before);
    sodium_memzero(after, sizeof after);
}

static void malformed_csv_is_refused(void) {
    make_keys();
    const char *rows[] = {"\n",
                          ",t,s\n",
                          "e,,s\n",
                          "e,t,\n",
                          "e,t\n",
                          "e,t,s,x\n",
                          "e,t,s,\n",
                          "e,t,a|b\n",
                          "e,t,a b\n",
                          "e,t,\x80\n",
                          ("e,t,aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                           "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n")};
    char *arguments[] = {"ticket_sign", "sign", "secret", "Key-1", "tickets.csv", NULL};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        write_csv(rows[i], strlen(rows[i]));
        TEST_ASSERT_EQUAL_INT(1, run_tool(arguments));
    }
    const char embedded_nul[] = "e,t,s\0junk\n";
    write_csv(embedded_nul, sizeof embedded_nul - 1);
    TEST_ASSERT_EQUAL_INT(1, run_tool(arguments));
}

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    tool = argv[1];
    UNITY_BEGIN();
    RUN_TEST(two_row_round_trip);
    RUN_TEST(existing_keys_are_preserved);
    RUN_TEST(malformed_csv_is_refused);
    return UNITY_END();
}
