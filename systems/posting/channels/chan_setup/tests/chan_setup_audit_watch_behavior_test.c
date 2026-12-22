#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"

static chan_setup_bench chan_setup_audit_watch_bench;
static chan_setup_audit_snapshot chan_setup_audit_watch_before;

static void chan_setup_audit_watch_fill_links(uint32_t count, uint8_t value) {
    chan_watch_book *watch = chan_setup_bench_watch();
    uint32_t index;
    for (index = 0u; index < count; index++) {
        watch->links[index].used = 1u;
        memset(watch->links[index].pub_id, value, CHANNELS_ID_BYTES);
    }
}

static void t_chan_setup_audit_watch_policy_alone_allowed(ctest_t *test) {
    channels_setup_audited audit = {0};
    uint8_t zeros[32] = {0};
    chan_setup_audit_open(test, &chan_setup_audit_watch_bench);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_watch_bench, 2u,
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":1}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_watch_bench, 3u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_watch_bench, CHANNELS_WATCH_CONFIG), 1u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_watch_bench, CHANNELS_WATCH_UNTIL_SET), 0u);
    CHECK(test, chan_setup_bench_audit(&chan_setup_audit_watch_bench, &audit));
    CHECK_EQ_MEM(test, audit.value_hash, 32u, zeros, 32u);
}

static void t_chan_setup_audit_watch_policy_min_and_max_allowed(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_watch_bench);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_watch_bench, 2u,
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":1}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_watch_bench, 3u);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_watch_bench, 2u,
        "{\"first_delay_s\":86400,\"repeat_s\":604800,\"watch_days\":90}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_watch_bench, 3u);
}

static void t_chan_setup_audit_watch_until_alone_allowed(ctest_t *test) {
    uint8_t raw[16] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u};
    uint8_t expected[32];
    channels_setup_audited audit = {0};
    CHECK(test, sha256_of(raw, 16u, expected));
    chan_setup_audit_open(test, &chan_setup_audit_watch_bench);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_watch_bench, 2u,
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1800009999}"),
        EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_watch_bench, 4u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_watch_bench, CHANNELS_WATCH_UNTIL_SET), 1u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_watch_bench, CHANNELS_WATCH_CONFIG), 0u);
    CHECK(test, chan_setup_bench_audit(&chan_setup_audit_watch_bench, &audit));
    CHECK_EQ_MEM(test, audit.value_hash, 32u, expected, 32u);
}

static void t_chan_setup_audit_watch_both_allowed(ctest_t *test) {
    uint8_t raw[16] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u};
    uint8_t expected[32];
    channels_setup_audited audit = {0};
    CHECK(test, sha256_of(raw, 16u, expected));
    chan_setup_audit_open(test, &chan_setup_audit_watch_bench);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_watch_bench, 2u,
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":1,\"channel\":1,"
        "\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1800009999}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_watch_bench, 5u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_watch_bench, CHANNELS_WATCH_CONFIG), 1u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_watch_bench, CHANNELS_WATCH_UNTIL_SET), 1u);
    CHECK(test, chan_setup_bench_audit(&chan_setup_audit_watch_bench, &audit));
    CHECK_EQ_MEM(test, audit.value_hash, 32u, expected, 32u);
}

static void t_chan_setup_audit_watch_links_1023_new_allowed(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_watch_bench);
    chan_setup_audit_watch_fill_links(1023u, 0xAAu);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_watch_bench, 2u,
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_watch_bench, 4u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_watch_bench, CHANNELS_WATCH_UNTIL_SET), 1u);
}

static void t_chan_setup_audit_watch_links_1024_existing_refused_full(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_watch_bench);
    chan_setup_audit_watch_fill_links(1024u, 0xAAu);
    chan_setup_audit_mark(&chan_setup_audit_watch_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_watch_bench, 2u,
        "{\"channel\":1,\"pub_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"until_utc\":1}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_watch_bench, &chan_setup_audit_watch_before, 6u);
}

static void t_chan_setup_audit_watch_links_1024_one_more_refused_full(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_watch_bench);
    chan_setup_audit_watch_fill_links(1024u, 0xAAu);
    chan_setup_audit_mark(&chan_setup_audit_watch_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_watch_bench, 2u,
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_watch_bench, &chan_setup_audit_watch_before, 6u);
}

CTEST_SUITE("chan_setup_audit_watch_behavior",
            {"watch_policy_alone_allowed", t_chan_setup_audit_watch_policy_alone_allowed},
            {"watch_policy_min_and_max_allowed", t_chan_setup_audit_watch_policy_min_and_max_allowed},
            {"watch_until_alone_allowed", t_chan_setup_audit_watch_until_alone_allowed},
            {"watch_both_allowed", t_chan_setup_audit_watch_both_allowed},
            {"watch_links_1023_new_allowed", t_chan_setup_audit_watch_links_1023_new_allowed},
            {"watch_links_1024_existing_refused_full",
             t_chan_setup_audit_watch_links_1024_existing_refused_full},
            {"watch_links_1024_one_more_refused_full",
             t_chan_setup_audit_watch_links_1024_one_more_refused_full})
