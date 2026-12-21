#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_setup/tests/posting_setup_bench.h"

static posting_setup_bench setup_rul_bench;

static void posting_setup_rul_open(ctest_t *test) {
    const char *owners[1] = {"owner@venue-example.test"};
    CHECK(test, posting_setup_bench_open(&setup_rul_bench));
    CHECK_EQ_I64(test, posting_setup_bench_add_person(&setup_rul_bench, 1u, "Owner", owners[0]), EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_seed_owners(&setup_rul_bench, owners, 1u, 100), EVTEST_OK);
}

static evtest_rc posting_setup_rul_ask(const char *args) {
    posting_setup_bench_call call = {.tool = 19u, .caller = 1u, .person = 1u, .args = args};
    return posting_setup_bench_ask(&setup_rul_bench, &call);
}

static void t_posting_setup_zone_and_cadence_rules(ctest_t *test) {
    posting_setup_rul_open(test);
    CHECK_EQ_I64(test, posting_setup_rul_ask("{\"kind\":\"zone\",\"std_offset_s\":0,\"dst_offset_s\":3600,"
                                             "\"dst_start_month\":0,\"dst_start_hour_utc\":0,"
                                             "\"dst_end_month\":0,\"dst_end_hour_utc\":0}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 1);
    CHECK_EQ_I64(test, posting_setup_rul_ask("{\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,"
                                             "\"dst_start_month\":3,\"dst_start_hour_utc\":1,"
                                             "\"dst_end_month\":10,\"dst_end_hour_utc\":1}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 0);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_rul_bench, EDITORIAL_RULE_ZONE_SET), 1);
    CHECK_EQ_I64(test, posting_setup_rul_ask("{\"kind\":\"cadence\",\"channel\":1,\"lead_s\":3600,\"min_gap_s\":600,"
                                             "\"max_per_day\":3,\"pref_hour\":12,\"pref_minute\":30,"
                                             "\"quiet_weekdays\":64,\"forbid_prices\":true,\"order_rank\":1}"),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 0);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_rul_bench, EDITORIAL_RULE_CADENCE_SET), 1);
}

static void t_posting_setup_quiet_date_dup_missing_cap(ctest_t *test) {
    rules_state *rules = posting_setup_bench_rules();
    posting_setup_rul_open(test);
    CHECK_EQ_I64(test, posting_setup_rul_ask("{\"kind\":\"quiet_date_remove\",\"local_day\":20000}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 1);
    CHECK_EQ_I64(test, posting_setup_rul_ask("{\"kind\":\"quiet_date_add\",\"local_day\":20000}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 0);
    for (int32_t day = 1; day <= 64; day++) {
        editorial_rule_quiet_date item = {.local_day = day};
        ev_head head = {.kind = EDITORIAL_RULE_QUIET_DATE_SET, .len = sizeof item, .seq = (uint64_t)day};
        CHECK(test, rules_fold(rules, &head, &item));
    }
    CHECK_EQ_I64(test, posting_setup_rul_ask("{\"kind\":\"quiet_date_add\",\"local_day\":1}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 1);
    CHECK_EQ_I64(test, posting_setup_rul_ask("{\"kind\":\"quiet_date_add\",\"local_day\":999}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 1);
}

static void t_posting_setup_term_utf8_hash_and_remove(ctest_t *test) {
    const char *word = "promo-word";
    uint8_t expect_hash[32];
    editorial_setup_audited audit;
    posting_setup_rul_open(test);
    CHECK(test, sha256_of(word, strlen(word), expect_hash));
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_rul_bench,
                                               &(posting_setup_bench_call){
                                                   .tool = 19u, .caller = 1u, .person = 1u,
                                                   .args = "{\"kind\":\"term_add\",\"term\":\"bad\\u0007\"}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 1);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_rul_bench,
                                               &(posting_setup_bench_call){
                                                   .tool = 19u, .caller = 1u, .person = 1u,
                                                   .args = "{\"kind\":\"term_add\",\"term\":\"promo-word\"}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 0);
    CHECK(test, posting_setup_bench_audit(&setup_rul_bench, &audit));
    CHECK_EQ_I64(test, memcmp(audit.value_hash, expect_hash, 32), 0);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_rul_bench,
                                               &(posting_setup_bench_call){
                                                   .tool = 19u, .caller = 1u, .person = 1u,
                                                   .args = "{\"kind\":\"term_remove\",\"term\":\"missing\"}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 1);
}

static void t_posting_setup_slot_requires_zone_and_exists(ctest_t *test) {
    rules_state *rules = posting_setup_bench_rules();
    editorial_rule_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    editorial_rule_slot_set slot = {.due_utc = 1800003600, .channel = 1u};
    ev_head head;
    posting_setup_rul_open(test);
    CHECK_EQ_I64(test, posting_setup_rul_ask("{\"kind\":\"slot_set\",\"channel\":1,"
                                             "\"event_id\":\"0102030405060708090a0b0c0d0e0f10\","
                                             "\"due_utc\":1800003600}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 1);
    head = (ev_head){.kind = EDITORIAL_RULE_ZONE_SET, .len = sizeof zone, .seq = 1u};
    CHECK(test, rules_fold(rules, &head, &zone));
    CHECK_EQ_I64(test, posting_setup_rul_ask("{\"kind\":\"slot_set\",\"channel\":1,"
                                             "\"event_id\":\"0102030405060708090a0b0c0d0e0f10\","
                                             "\"due_utc\":1800003600}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 0);
    slot.event_id[0] = 0x01u;
    head = (ev_head){.kind = EDITORIAL_RULE_SLOT_SET, .len = sizeof slot, .seq = 2u};
    CHECK(test, rules_fold(rules, &head, &slot));
    CHECK_EQ_I64(test, posting_setup_rul_ask("{\"kind\":\"slot_remove\",\"channel\":1,"
                                             "\"event_id\":\"01000000000000000000000000000000\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_rul_bench.reply_error, 0);
    CHECK(test, posting_setup_bench_records_valid(&setup_rul_bench));
}

CTEST_SUITE("posting_setup_rules",
            {"zone_and_cadence_rules", t_posting_setup_zone_and_cadence_rules},
            {"quiet_date_dup_missing_cap", t_posting_setup_quiet_date_dup_missing_cap},
            {"term_utf8_hash_and_remove", t_posting_setup_term_utf8_hash_and_remove},
            {"slot_requires_zone_and_exists", t_posting_setup_slot_requires_zone_and_exists})
