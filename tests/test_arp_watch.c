#include "arp_watch.h"
#include "unity.h"
#include <string.h>

static const unsigned char own_ip[ARP_IPV4_SIZE] = {10, 77, 10, 11};
static const unsigned char own_mac[ARP_MAC_SIZE] = {0x02, 0, 0, 0, 0, 1};
static const unsigned char other_mac[ARP_MAC_SIZE] = {0x02, 0xab, 0xcd, 0xef, 0, 2};
static const unsigned char announcement[ARP_PAYLOAD_SIZE] = {
    0,  1,  8,  0,  6, 4, 0, 1, 0x02, 0xab, 0xcd, 0xef, 0,  2,
    10, 77, 10, 11, 0, 0, 0, 0, 0,    0,    10,   77,   10, 11};

void setUp(void) {}
void tearDown(void) {}

static void announcement_claims_own_address(void) {
    unsigned char mac[ARP_MAC_SIZE] = {0};
    TEST_ASSERT_TRUE(arp_watch_conflict(announcement, sizeof announcement, own_ip, own_mac, mac));
    TEST_ASSERT_EQUAL_MEMORY(other_mac, mac, sizeof mac);
}

static void request_for_another_target_claims_own_address(void) {
    unsigned char payload[ARP_PAYLOAD_SIZE];
    memcpy(payload, announcement, sizeof payload);
    payload[27] = 2;
    unsigned char mac[ARP_MAC_SIZE] = {0};
    TEST_ASSERT_TRUE(arp_watch_conflict(payload, sizeof payload, own_ip, own_mac, mac));
    TEST_ASSERT_EQUAL_MEMORY(other_mac, mac, sizeof mac);
}

static void reply_claims_own_address(void) {
    unsigned char payload[ARP_PAYLOAD_SIZE];
    memcpy(payload, announcement, sizeof payload);
    payload[7] = 2;
    unsigned char mac[ARP_MAC_SIZE] = {0};
    TEST_ASSERT_TRUE(arp_watch_conflict(payload, sizeof payload, own_ip, own_mac, mac));
    TEST_ASSERT_EQUAL_MEMORY(other_mac, mac, sizeof mac);
}

static void own_mac_is_not_a_conflict(void) {
    unsigned char payload[ARP_PAYLOAD_SIZE];
    memcpy(payload, announcement, sizeof payload);
    memcpy(payload + 8, own_mac, sizeof own_mac);
    unsigned char mac[ARP_MAC_SIZE];
    TEST_ASSERT_FALSE(arp_watch_conflict(payload, sizeof payload, own_ip, own_mac, mac));
}

static void request_for_own_address_is_not_a_conflict(void) {
    unsigned char payload[ARP_PAYLOAD_SIZE];
    memcpy(payload, announcement, sizeof payload);
    payload[17] = 12;
    unsigned char mac[ARP_MAC_SIZE];
    TEST_ASSERT_FALSE(arp_watch_conflict(payload, sizeof payload, own_ip, own_mac, mac));
}

static void truncated_payload_is_not_a_conflict(void) {
    unsigned char mac[ARP_MAC_SIZE];
    for (size_t length = 0; length < sizeof announcement; ++length)
        TEST_ASSERT_FALSE(arp_watch_conflict(announcement, length, own_ip, own_mac, mac));
}

static void other_arp_formats_are_not_conflicts(void) {
    for (size_t field = 0; field < 8; ++field) {
        unsigned char payload[ARP_PAYLOAD_SIZE];
        memcpy(payload, announcement, sizeof payload);
        payload[field] = 0xff;
        unsigned char mac[ARP_MAC_SIZE];
        TEST_ASSERT_FALSE(arp_watch_conflict(payload, sizeof payload, own_ip, own_mac, mac));
    }
}

static void same_mac_is_reported_every_ten_seconds(void) {
    arp_watch_limit limit = {0};
    TEST_ASSERT_TRUE(arp_watch_report(&limit, other_mac, 0));
    TEST_ASSERT_FALSE(arp_watch_report(&limit, other_mac, 9));
    TEST_ASSERT_TRUE(arp_watch_report(&limit, other_mac, 10));
    TEST_ASSERT_FALSE(arp_watch_report(&limit, other_mac, 19));
    TEST_ASSERT_TRUE(arp_watch_report(&limit, other_mac, 20));
}

static void different_mac_is_reported_immediately(void) {
    arp_watch_limit limit = {0};
    const unsigned char next_mac[ARP_MAC_SIZE] = {0x02, 0, 0, 0, 0, 3};
    TEST_ASSERT_TRUE(arp_watch_report(&limit, other_mac, 100));
    TEST_ASSERT_TRUE(arp_watch_report(&limit, next_mac, 101));
    TEST_ASSERT_FALSE(arp_watch_report(&limit, next_mac, 102));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(announcement_claims_own_address);
    RUN_TEST(request_for_another_target_claims_own_address);
    RUN_TEST(reply_claims_own_address);
    RUN_TEST(own_mac_is_not_a_conflict);
    RUN_TEST(request_for_own_address_is_not_a_conflict);
    RUN_TEST(truncated_payload_is_not_a_conflict);
    RUN_TEST(other_arp_formats_are_not_conflicts);
    RUN_TEST(same_mac_is_reported_every_ten_seconds);
    RUN_TEST(different_mac_is_reported_immediately);
    return UNITY_END();
}
