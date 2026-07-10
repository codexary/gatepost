#include "dc_dns.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void failure_before_any_answer_is_never_resolved(void) {
    dc_dns dns = {0};
    TEST_ASSERT_EQUAL_INT(DC_DNS_NEVER_RESOLVED, dc_dns_update(&dns, 100, false));
    TEST_ASSERT_EQUAL_INT(DNS_FAILED, dns.state);
    TEST_ASSERT_EQUAL_INT(DC_DNS_NONE, dc_dns_update(&dns, 200, false));
}

static void first_answer_is_resolved_even_after_failures(void) {
    dc_dns dns = {0};
    TEST_ASSERT_EQUAL_INT(DC_DNS_RESOLVED, dc_dns_update(&dns, 100, true));
    TEST_ASSERT_EQUAL_INT(DC_DNS_NONE, dc_dns_update(&dns, 105, true));
    dc_dns late = {0};
    (void)dc_dns_update(&late, 100, false);
    TEST_ASSERT_EQUAL_INT(DC_DNS_RESOLVED, dc_dns_update(&late, 103, true));
}

static void failure_within_grace_keeps_last_good_address(void) {
    dc_dns dns = {0};
    (void)dc_dns_update(&dns, 100, true);
    TEST_ASSERT_EQUAL_INT(DC_DNS_STALE, dc_dns_update(&dns, 105, false));
    TEST_ASSERT_EQUAL_INT(DC_DNS_NONE, dc_dns_update(&dns, 130, false));
    TEST_ASSERT_EQUAL_INT(DNS_STALE, dns.state);
    TEST_ASSERT_EQUAL_INT(DC_DNS_RECOVERED, dc_dns_update(&dns, 131, true));
}

static void failure_after_grace_is_stale_expired(void) {
    dc_dns dns = {0};
    (void)dc_dns_update(&dns, 100, true);
    (void)dc_dns_update(&dns, 105, false);
    TEST_ASSERT_EQUAL_INT(DC_DNS_STALE_EXPIRED, dc_dns_update(&dns, 131, false));
    TEST_ASSERT_EQUAL_INT(DNS_FAILED, dns.state);
    TEST_ASSERT_EQUAL_INT(DC_DNS_NONE, dc_dns_update(&dns, 140, false));
    TEST_ASSERT_EQUAL_INT(DC_DNS_RECOVERED, dc_dns_update(&dns, 141, true));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(failure_before_any_answer_is_never_resolved);
    RUN_TEST(first_answer_is_resolved_even_after_failures);
    RUN_TEST(failure_within_grace_keeps_last_good_address);
    RUN_TEST(failure_after_grace_is_stale_expired);
    return UNITY_END();
}
