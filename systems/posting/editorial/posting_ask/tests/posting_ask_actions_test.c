#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

static posting_ask_bench ask_act_bench;
static char ask_act_json[16384];
static char ask_act_long_note[520];

static void posting_ask_act_setup(ctest_t *test) {
    CHECK(test, posting_ask_bench_open(&ask_act_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_act_bench, 5, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&ask_act_bench, 5, 1), EVTEST_OK);
}

static void posting_ask_act_ask(ctest_t *test, uint16_t tool, const char *args, editorial_posting_answered *ans) {
    posting_ask_bench_call call = {.tool = tool, .caller = 1, .person = 5, .args = args};
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_act_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_act_bench, ans));
}

static void posting_ask_act_seed(uint32_t num, int64_t offset_s, const char *text, uint8_t out_hash[32]) {
    posting_ask_bench_post_spec spec = {.num = num, .channel = 1,
                                        .start_utc = POSTING_ASK_BENCH_START_UTC + offset_s, .text = text};
    (void)posting_ask_bench_seed_post(&spec, out_hash);
}

static void posting_ask_act_post_hex(uint8_t tag, uint32_t num, char out[33]) {
    uint8_t item[16];
    posting_ask_bench_id(item, tag, num);
    posting_ask_bench_hex(item, 16, out);
}

static void posting_ask_act_approve_num(ctest_t *test, uint32_t num, const uint8_t hash[32],
                                        editorial_posting_answered *ans) {
    char hex_post[33];
    char hex_hash[65];
    posting_ask_act_post_hex(0x10u, num, hex_post);
    posting_ask_bench_hex(hash, 32, hex_hash);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                   hex_post, hex_hash);
    posting_ask_act_ask(test, 3, ask_act_json, ans);
}

static void t_posting_ask_waiting_and_show(ctest_t *test) {
    editorial_posting_answered ans;
    char hex_post[33];
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Hello show", NULL);
    posting_ask_act_post_hex(0x10u, 1u, hex_post);
    posting_ask_act_ask(test, 0, "{\"offset\":2,\"limit\":16}", &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.revision, 2);
    CHECK_EQ_U64(test, ans.count, 16);
    posting_ask_act_ask(test, 0, "{\"limit\":17}", &ans);
    CHECK_EQ_U64(test, ans.reason, 35);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\"}", hex_post);
    posting_ask_act_ask(test, 1, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.has_blob, 1);
    posting_ask_act_ask(test, 1, "{\"post_id\":\"10000000000000000000000000000099\"}", &ans);
    CHECK_EQ_U64(test, ans.outcome, 3);
    CHECK_EQ_U64(test, ans.reason, 36);
}

static void t_posting_ask_where_action(ctest_t *test) {
    editorial_posting_answered ans;
    char hex_event[33];
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Hello where", NULL);
    posting_ask_act_post_hex(0x20u, 1u, hex_event);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"event_id\":\"%s\"}", hex_event);
    posting_ask_act_ask(test, 8, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.count, 1);
    posting_ask_act_ask(test, 8, "{\"event_id\":\"20000000000000000000000000000099\"}", &ans);
    CHECK_EQ_U64(test, ans.outcome, 3);
    CHECK_EQ_U64(test, ans.reason, 37);
}

static void t_posting_ask_edit_blob_checks(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t blob_hash[32];
    char hex_post[33];
    char hex_blob[65];
    const unsigned char *body = (const unsigned char *)"Updated text body";
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Original", NULL);
    posting_ask_act_post_hex(0x10u, 1u, hex_post);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\",\"text\":\"inline\"}", hex_post);
    posting_ask_act_ask(test, 2, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 39);
    posting_ask_bench_put_blob(&ask_act_bench, body, 17u, blob_hash);
    posting_ask_bench_hex(blob_hash, 32, hex_blob);
    (void)snprintf(ask_act_json, sizeof ask_act_json,
                   "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":17}}", hex_post, hex_blob);
    ask_act_bench.hide_blobs = true;
    posting_ask_act_ask(test, 2, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 41);
    ask_act_bench.hide_blobs = false;
    posting_ask_bench_corrupt_blob(&ask_act_bench, 0, 'X');
    posting_ask_act_ask(test, 2, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 42);
    posting_ask_bench_corrupt_blob(&ask_act_bench, 0, 'U');
    posting_ask_act_ask(test, 2, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.revision, 2);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_act_bench, EDITORIAL_EDIT_WANTED), 1);
}

static void t_posting_ask_approve_checks(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t event_id[16];
    uint8_t good_hash[32];
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Valid draft", good_hash);
    posting_ask_bench_id(event_id, 0x20u, 1u);
    posting_ask_act_approve_num(test, 1, good_hash, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_act_bench, EDITORIAL_APPROVE_WANTED), 1);
    good_hash[0] ^= 0xFFu;
    posting_ask_act_approve_num(test, 1, good_hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 38);
    CHECK(test, posting_ask_bench_seed_event_cut(event_id, 1u));
    good_hash[0] ^= 0xFFu;
    posting_ask_act_approve_num(test, 1, good_hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 5);
}

static void t_posting_ask_approve_rules_refusals(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t hash[32];
    rules_cadence_set cadence = {.channel = 1, .forbid_prices = 1};
    posting_ask_act_setup(test);
    CHECK_EQ_U64(test, rules_apply_term_add(posting_ask_bench_rules(), (const uint8_t *)"banned", 6), 0);
    CHECK_EQ_U64(test, rules_apply_cadence(posting_ask_bench_rules(), &cadence), 0);
    posting_ask_act_seed(1, 100, "has banned word", hash);
    posting_ask_act_approve_num(test, 1, hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 45);
    posting_ask_act_seed(2, 100, "entry 25 EUR", hash);
    posting_ask_act_approve_num(test, 2, hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 46);
    posting_ask_act_seed(3, 100, "bad \xFF byte", hash);
    posting_ask_act_approve_num(test, 3, hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 47);
}

static size_t posting_ask_act_add_pair(size_t used, uint32_t num, const uint8_t hash[32], bool comma) {
    char hex_post[33];
    char hex_hash[65];
    posting_ask_act_post_hex(0x10u, num, hex_post);
    posting_ask_bench_hex(hash, 32, hex_hash);
    return used + (size_t)snprintf(ask_act_json + used, sizeof ask_act_json - used,
                                   "%s{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                                   comma ? "," : "", hex_post, hex_hash);
}

static void t_posting_ask_approve_period_mixed_and_unlisted(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t hash_one[32];
    uint8_t hash_two[32];
    uint8_t hash_out[32];
    size_t used;
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "In one", hash_one);
    posting_ask_act_seed(2, 200, "In two", hash_two);
    posting_ask_act_seed(3, 250, "Unlisted", NULL);
    posting_ask_act_seed(4, 9000, "Outside", hash_out);
    hash_two[0] ^= 0x55u;
    used = (size_t)snprintf(ask_act_json, sizeof ask_act_json, "{\"from_utc\":%d,\"to_utc\":%d,\"items\":[",
                            POSTING_ASK_BENCH_START_UTC, POSTING_ASK_BENCH_START_UTC + 1000);
    used = posting_ask_act_add_pair(used, 1, hash_one, false);
    used = posting_ask_act_add_pair(used, 2, hash_two, true);
    used = posting_ask_act_add_pair(used, 4, hash_out, true);
    (void)snprintf(ask_act_json + used, sizeof ask_act_json - used, "]}");
    posting_ask_act_ask(test, 4, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.count, 1);
    CHECK_EQ_U64(test, ans.refused_count, 2);
    CHECK_EQ_U64(test, ans.revision, 1);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_act_bench, EDITORIAL_APPROVE_WANTED), 1);
}

static void t_posting_ask_approve_period_cap_65_and_dup(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t fake_hash[32];
    size_t used;
    memset(fake_hash, 0xAA, sizeof fake_hash);
    posting_ask_act_setup(test);
    used = (size_t)snprintf(ask_act_json, sizeof ask_act_json, "{\"from_utc\":1,\"to_utc\":2,\"items\":[");
    for (uint32_t num = 1; num <= 65u; num++) {
        used = posting_ask_act_add_pair(used, num, fake_hash, num > 1u);
    }
    (void)snprintf(ask_act_json + used, sizeof ask_act_json - used, "]}");
    posting_ask_act_ask(test, 4, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 44);
    posting_ask_act_ask(test, 4, "{\"from_utc\":10,\"to_utc\":5,\"items\":[]}", &ans);
    CHECK_EQ_U64(test, ans.reason, 43);
    used = (size_t)snprintf(ask_act_json, sizeof ask_act_json, "{\"from_utc\":1,\"to_utc\":2,\"items\":[");
    used = posting_ask_act_add_pair(used, 1, fake_hash, false);
    used = posting_ask_act_add_pair(used, 1, fake_hash, true);
    (void)snprintf(ask_act_json + used, sizeof ask_act_json - used, "]}");
    posting_ask_act_ask(test, 4, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 35);
}

static void t_posting_ask_reject_withdraw_and_schedule(ctest_t *test) {
    editorial_posting_answered ans;
    char hex_post[33];
    posts_entry *slot;
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Sched body", NULL);
    posting_ask_act_post_hex(0x10u, 1u, hex_post);
    memset(ask_act_long_note, 'a', 513);
    ask_act_long_note[513] = '\0';
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\",\"note\":\"%s\"}",
                   hex_post, ask_act_long_note);
    posting_ask_act_ask(test, 5, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 3);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\",\"due_utc\":%d}",
                   hex_post, POSTING_ASK_BENCH_START_UTC + 50);
    posting_ask_act_ask(test, 7, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 6);
    slot = &posting_ask_bench_posts()->entries[0];
    slot->state = EDITORIAL_POST_APPROVED_STATE;
    memcpy(slot->approved_hash, slot->content_hash, 32);
    slot->approver = 5u;
    posting_ask_act_ask(test, 7, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_act_bench, EDITORIAL_SCHEDULE_WANTED), 1);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\",\"reason_code\":2,\"note\":\"stop\"}", hex_post);
    posting_ask_act_ask(test, 6, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_act_bench, EDITORIAL_WITHDRAW_WANTED), 1);
}

static void t_posting_ask_cut_checks_used_fields_only(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t event_id[16];
    uint8_t hash[32];
    drafting_event *ev_slot;
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Uses desc only", hash);
    posting_ask_bench_id(event_id, 0x20u, 1u);
    CHECK(test, posting_ask_bench_seed_event_cut(event_id, 0x0020u));
    ev_slot = &posting_ask_bench_drafting()->events[0];
    ev_slot->description_en_bytes = 14u;
    posting_ask_act_approve_num(test, 1, hash, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    posting_ask_act_seed(2, 100, "Used field cut", hash);
    posting_ask_bench_id(event_id, 0x20u, 2u);
    CHECK(test, posting_ask_bench_seed_event_cut(event_id, 0x0002u));
    ev_slot = &posting_ask_bench_drafting()->events[1];
    ev_slot->description_en_bytes = 14u;
    posting_ask_act_approve_num(test, 2, hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 5);
}

CTEST_SUITE("posting_ask_actions",
            {"waiting_and_show", t_posting_ask_waiting_and_show},
            {"where_action", t_posting_ask_where_action},
            {"edit_blob_checks", t_posting_ask_edit_blob_checks},
            {"approve_checks", t_posting_ask_approve_checks},
            {"approve_rules_refusals", t_posting_ask_approve_rules_refusals},
            {"approve_period_mixed_and_unlisted", t_posting_ask_approve_period_mixed_and_unlisted},
            {"approve_period_cap_65_and_dup", t_posting_ask_approve_period_cap_65_and_dup},
            {"reject_withdraw_and_schedule", t_posting_ask_reject_withdraw_and_schedule},
            {"cut_checks_used_fields_only", t_posting_ask_cut_checks_used_fields_only})
