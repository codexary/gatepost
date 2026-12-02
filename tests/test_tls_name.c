#include "tls_name.h"
#include "unity.h"
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

static void accepts_dns_names_and_default(void) {
    TEST_ASSERT_EQUAL_STRING("hub.venue.lan", gate_tls_server_name(NULL));
    const char *names[] = {"a", "HUB.venue.lan", "a-b.0-9", "1.2"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i)
        TEST_ASSERT_EQUAL_PTR(names[i], gate_tls_server_name(names[i]));

    char longest[254];
    memset(longest, 'a', sizeof longest - 1);
    longest[63] = longest[127] = longest[191] = '.';
    longest[253] = '\0';
    TEST_ASSERT_EQUAL_PTR(longest, gate_tls_server_name(longest));
}

static void rejects_invalid_dns_names(void) {
    const char *invalid[] = {"",         ".hub",     "hub..lan", "hub.",    "-hub.lan", "hub.-lan",
                             "hub-.lan", "hub.lan-", "hub_lan",  "hub/lan", "hub:7000", "hub lan"};
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i)
        TEST_ASSERT_NULL(gate_tls_server_name(invalid[i]));

    char long_label[65];
    memset(long_label, 'a', sizeof long_label - 1);
    long_label[64] = '\0';
    TEST_ASSERT_NULL(gate_tls_server_name(long_label));

    char long_name[255];
    memset(long_name, 'a', sizeof long_name - 1);
    long_name[63] = long_name[127] = long_name[191] = '.';
    long_name[254] = '\0';
    TEST_ASSERT_NULL(gate_tls_server_name(long_name));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(accepts_dns_names_and_default);
    RUN_TEST(rejects_invalid_dns_names);
    return UNITY_END();
}
