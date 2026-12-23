#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_bench.h"

static chan_setup_bench chan_act_bench;

static void chan_setup_act_open(ctest_t *test) {
    const char *owners[1] = {"owner@venue-example.test"};
    CHECK(test, chan_setup_bench_open(&chan_act_bench));
    CHECK_EQ_I64(test, chan_setup_bench_add_person(&chan_act_bench, 1u, "Owner", owners[0]), EVTEST_OK);
    CHECK_EQ_I64(test, chan_setup_bench_seed_owners(&chan_act_bench, owners, 1u, 100), EVTEST_OK);
}

static void t_chan_setup_switch_prereqs_and_off(ctest_t *test) {
    chan_setup_act_open(test);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench,
                                            &(chan_setup_bench_call){
                                                .tool = 1u, .caller = 1u, .person = 1u,
                                                .args = "{\"channel\":1,\"enabled\":true,"
                                                        "\"old_publisher_stopped\":true}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 1);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench,
                                            &(chan_setup_bench_call){
                                                .tool = 1u, .caller = 1u, .person = 1u,
                                                .args = "{\"channel\":1,\"enabled\":false}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 0);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_act_bench, CHANNELS_SWITCH_SET), 1);
    chan_setup_bench_seed_ready_channel(1u, 1u, false, true);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench,
                                            &(chan_setup_bench_call){
                                                .tool = 1u, .caller = 1u, .person = 1u,
                                                .args = "{\"channel\":1,\"enabled\":true,"
                                                        "\"old_publisher_stopped\":true}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 1);
}

static void t_chan_setup_switch_ids_cutover_and_allow(ctest_t *test) {
    chan_setup_act_open(test);
    chan_setup_bench_seed_ready_channel(1u, 1u, true, false);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench,
                                            &(chan_setup_bench_call){
                                                .tool = 1u, .caller = 1u, .person = 1u,
                                                .args = "{\"channel\":1,\"enabled\":true,"
                                                        "\"old_publisher_stopped\":true}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 1);
    chan_setup_bench_seed_ready_channel(1u, 1u, true, true);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench,
                                            &(chan_setup_bench_call){
                                                .tool = 1u, .caller = 1u, .person = 1u,
                                                .args = "{\"channel\":1,\"enabled\":true}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 1);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench,
                                            &(chan_setup_bench_call){
                                                .tool = 1u, .caller = 1u, .person = 1u,
                                                .args = "{\"channel\":1,\"enabled\":true,"
                                                        "\"old_publisher_stopped\":true}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 0);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_act_bench, CHANNELS_SWITCH_SET), 1);
}

static void chan_setup_act_fill_links(void) {
    chan_watch_book *watch = chan_setup_bench_watch();
    for (uint32_t idx = 0u; idx < 1024u; idx++) {
        watch->links[idx].used = 1u;
        watch->links[idx].pub_id[0] = 0xAAu;
    }
}

static void t_chan_setup_watch_policy_until_and_cap(ctest_t *test) {
    uint8_t pub_id[16] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u};
    uint8_t expect_hash[32];
    channels_setup_audited audit;
    chan_setup_act_open(test);
    CHECK(test, sha256_of(pub_id, 16u, expect_hash));
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench, &(chan_setup_bench_call){
        .tool = 2u, .caller = 1u, .person = 1u, .args = "{\"first_delay_s\":60}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 1);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench, &(chan_setup_bench_call){
        .tool = 2u, .caller = 1u, .person = 1u,
        .args = "{\"first_delay_s\":120,\"repeat_s\":600,\"watch_days\":7,\"channel\":1,"
                "\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1800009999}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 0);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_act_bench, CHANNELS_WATCH_CONFIG), 1);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_act_bench, CHANNELS_WATCH_UNTIL_SET), 1);
    CHECK(test, chan_setup_bench_audit(&chan_act_bench, &audit));
    CHECK_EQ_I64(test, memcmp(audit.value_hash, expect_hash, 32u), 0);
    chan_setup_act_fill_links();
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench, &(chan_setup_bench_call){
        .tool = 2u, .caller = 1u, .person = 1u,
        .args = "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1800009999}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 1);
}

static void t_chan_setup_show_and_table(ctest_t *test) {
    chan_setup_act_open(test);
    chan_setup_bench_seed_ready_channel(1u, 1u, true, true);
    chan_setup_bench_sync()->channels[0].switch_on = 1u;
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench,
                                            &(chan_setup_bench_call){.tool = 0u, .caller = 1u, .person = 1u,
                                                                     .args = "{\"channel\":1}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 0);
    CHECK(test, strstr(chan_act_bench.reply_text, "switch=1") != NULL);
    CHECK(test, strstr(chan_act_bench.reply_text, "route=1") != NULL);
    CHECK(test, strstr(chan_act_bench.reply_text, "ids=1") != NULL);
    CHECK_EQ_U64(test, chan_setup_tool_table.tool_count, 5);
    CHECK(test, chan_setup_bench_records_valid(&chan_act_bench));
}


static void chan_setup_act_fill_status_channel(uint8_t channel) {
    chan_sync_channel *sync = &chan_setup_bench_sync()->channels[channel - 1u];
    chan_setup_bench_seed_ready_channel(channel, channel <= 8u ? channel : 1u, true, true);
    sync->has_desc = 1u;
    sync->mode = EDITORIAL_MODE_API;
    sync->switch_on = 1u;
    sync->halted = 1u;
    sync->halt_reason = CHANNELS_ALERT_AUTH_EXPIRED;
    sync->last_ok_set = 1u;
    sync->last_ok_utc = 1800000000;
    sync->last_ok_remote_bytes = 6u;
    memcpy(sync->last_ok_remote_id, "post99", 6u);
    sync->last_fail_set = 1u;
    sync->last_fail_utc = 1800000100;
    sync->last_fail_result = CHANNELS_RESULT_CONTENT_REFUSED;
    sync->last_fail_outcome = OUTCALL_OUTCOME_REFUSED;
    sync->last_fail_status = 422u;
}

static void t_chan_setup_status_reports_success_failure_and_halt(ctest_t *test) {
    chan_setup_act_open(test);
    chan_setup_act_fill_status_channel(1u);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench,
                                            &(chan_setup_bench_call){.tool = 3u, .caller = 1u, .person = 1u,
                                                                     .args = "{\"channel\":1}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 0);
    CHECK(test, strstr(chan_act_bench.reply_text, "ch=1 mode=api switch=on halted=yes why=the key is wrong or has expired") != NULL);
    CHECK(test, strstr(chan_act_bench.reply_text, "ok_utc=1800000000 ok_id=post99") != NULL);
    CHECK(test, strstr(chan_act_bench.reply_text,
                       "fail_utc=1800000100 fail_class=content_refused fail_reason=refused fail_status=422") != NULL);
}

static void t_chan_setup_status_all_channels_fit_and_skip_empty(ctest_t *test) {
    chan_setup_act_open(test);
    for (uint8_t channel = 1u; channel <= 16u; channel++) {
        chan_setup_act_fill_status_channel(channel);
    }
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_act_bench,
                                            &(chan_setup_bench_call){.tool = 3u, .caller = 1u, .person = 1u,
                                                                     .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_act_bench.reply_error, 0);
    CHECK(test, strstr(chan_act_bench.reply_text, "ch=16 mode=api switch=on halted=yes") != NULL);
    CHECK(test, chan_act_bench.reply_len < 8192u);
    CHECK(test, strstr(chan_act_bench.reply_text, "token") == NULL);
}

CTEST_SUITE("chan_setup_actions",
            {"switch_prereqs_and_off", t_chan_setup_switch_prereqs_and_off},
            {"switch_ids_cutover_and_allow", t_chan_setup_switch_ids_cutover_and_allow},
            {"watch_policy_until_and_cap", t_chan_setup_watch_policy_until_and_cap},
            {"show_and_table", t_chan_setup_show_and_table},
            {"status_reports_success_failure_and_halt", t_chan_setup_status_reports_success_failure_and_halt},
            {"status_all_channels_fit_and_skip_empty", t_chan_setup_status_all_channels_fit_and_skip_empty})
