#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "posting_ask_audit_kit.h"

static char posting_ask_audit_state_json[16384];

static void posting_ask_audit_state_open(ctest_t *test) {
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
}

static void posting_ask_audit_state_seed(ctest_t *test, uint32_t num, const char *text,
                                         uint8_t hash[EDITORIAL_HASH_BYTES]) {
    posting_ask_bench_post_spec spec = {.num = num, .channel = 1u,
                                        .start_utc = POSTING_ASK_BENCH_START_UTC + 100, .text = text};
    CHECK(test, posting_ask_bench_seed_post(&spec, hash));
}

static size_t posting_ask_audit_state_add_pair(size_t used, uint32_t num, const uint8_t hash[EDITORIAL_HASH_BYTES],
                                               bool comma) {
    char identifier[33];
    char hash_hex[65];
    posting_ask_audit_id_hex(0x10u, num, identifier);
    posting_ask_audit_hash_hex(hash, hash_hex);
    return used + (size_t)snprintf(posting_ask_audit_state_json + used, sizeof posting_ask_audit_state_json - used,
                                   "%s{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                                   comma ? "," : "", identifier, hash_hex);
}

static void posting_ask_audit_state_edit_args(char *args, size_t cap, const uint8_t hash[EDITORIAL_HASH_BYTES]) {
    char hash_hex[65];
    posting_ask_audit_hash_hex(hash, hash_hex);
    (void)snprintf(args, cap, "{\"post_id\":\"10000000000000000000000000000001\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":17}}",
                   hash_hex);
}

static void t_posting_ask_audit_edit_target_state_refused(ctest_t *test) {
    static const uint8_t bad_states[] = {EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_SCHEDULED_STATE};
    char args[192];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    const char *body = "seventeen bytes!!";
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Original text", hash);
    posting_ask_audit_put_blob(body, 17u, hash);
    posting_ask_audit_state_edit_args(args, sizeof args, hash);
    for (uint32_t idx = 0u; idx < sizeof bad_states / sizeof bad_states[0]; idx++) {
        posting_ask_bench_posts()->entries[0].state = bad_states[idx];
        posting_ask_audit_snapshot();
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_TRANSITION);
    }
}

static void t_posting_ask_audit_edit_target_allowed_states(ctest_t *test) {
    static const uint8_t good_states[] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_STALE_STATE,
                                          EDITORIAL_POST_REJECTED_STATE, EDITORIAL_POST_WITHDRAWN_STATE};
    char args[192];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    const char *body = "seventeen bytes!!";
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Original text", hash);
    posting_ask_audit_put_blob(body, 17u, hash);
    posting_ask_audit_state_edit_args(args, sizeof args, hash);
    for (uint32_t idx = 0u; idx < sizeof good_states / sizeof good_states[0]; idx++) {
        posting_ask_bench_posts()->entries[0].state = good_states[idx];
        posting_ask_audit_snapshot();
        posting_ask_audit_ok(test, &call);
        CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_EDIT_WANTED), 1u);
    }
}

static void t_posting_ask_audit_edit_target_revision_max_refused(ctest_t *test) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000001\","
                                           "\"text_blob\":{\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"bytes\":0}}"};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Original text", NULL);
    posting_ask_bench_posts()->entries[0].revision = UINT32_MAX;
    posting_ask_audit_snapshot();
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_RULE);
}

static void t_posting_ask_audit_edit_corrupted_channel_refused(ctest_t *test) {
    static const uint8_t bad_channels[] = {0u, 17u, 255u};
    char args[192];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    const char *body = "seventeen bytes!!";
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Original text", hash);
    posting_ask_audit_put_blob(body, 17u, hash);
    posting_ask_audit_state_edit_args(args, sizeof args, hash);
    for (uint32_t idx = 0u; idx < sizeof bad_channels / sizeof bad_channels[0]; idx++) {
        posting_ask_bench_posts()->entries[0].channel = bad_channels[idx];
        posting_ask_audit_snapshot();
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_CHANNEL);
    }
}

static void t_posting_ask_audit_edit_corrupted_images_refused(ctest_t *test) {
    static const uint8_t bad_images[] = {5u, 255u};
    char args[192];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    const char *body = "seventeen bytes!!";
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Original text", hash);
    posting_ask_audit_put_blob(body, 17u, hash);
    posting_ask_audit_state_edit_args(args, sizeof args, hash);
    for (uint32_t idx = 0u; idx < sizeof bad_images / sizeof bad_images[0]; idx++) {
        posting_ask_bench_posts()->entries[0].image_count = bad_images[idx];
        posting_ask_audit_snapshot();
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_TOO_MANY_IMAGES);
    }
}

static void t_posting_ask_audit_edit_corrupted_brand_refused(ctest_t *test) {
    char args[192];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    const char *body = "seventeen bytes!!";
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Original text", hash);
    posting_ask_audit_put_blob(body, 17u, hash);
    posting_ask_audit_state_edit_args(args, sizeof args, hash);
    posting_ask_bench_posts()->entries[0].brand = 0u;
    posting_ask_audit_snapshot();
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_RULE);
}

static void t_posting_ask_audit_approve_state_refused(ctest_t *test) {
    static const uint8_t bad_states[] = {EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_APPROVED_STATE,
                                         EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_POST_REJECTED_STATE,
                                         EDITORIAL_POST_WITHDRAWN_STATE};
    char args[160];
    char identifier[33];
    char hash_hex[65];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", hash);
    posting_ask_audit_id_hex(0x10u, 1u, identifier);
    posting_ask_audit_hash_hex(hash, hash_hex);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}", identifier, hash_hex);
    for (uint32_t idx = 0u; idx < sizeof bad_states / sizeof bad_states[0]; idx++) {
        posting_ask_bench_posts()->entries[0].state = bad_states[idx];
        posting_ask_audit_snapshot();
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_TRANSITION);
    }
}

static void t_posting_ask_audit_approve_stale_hash_refused(ctest_t *test) {
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000001\","
                                           "\"content_hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}"};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", hash);
    posting_ask_audit_snapshot();
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_STALE_HASH);
}

static void t_posting_ask_audit_approve_cut_field_refused(ctest_t *test) {
    char args[160];
    char identifier[33];
    char hash_hex[65];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", hash);
    posting_ask_bench_id(event_id, 0x20u, 1u);
    CHECK(test, posting_ask_bench_seed_event_cut(event_id, 0x0002u));
    posting_ask_bench_drafting()->events[0].description_en_bytes = 14u;
    posting_ask_audit_id_hex(0x10u, 1u, identifier);
    posting_ask_audit_hash_hex(hash, hash_hex);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}", identifier, hash_hex);
    posting_ask_audit_snapshot();
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_CUT_FIELD);
}

static char posting_ask_audit_state_words[EDITORIAL_POSTING_TAIL_MAX + 1];

static void posting_ask_audit_state_check_quote(ctest_t *test, const char *want) {
    memset(posting_ask_audit_state_words, 0, sizeof posting_ask_audit_state_words);
    CHECK(test, posting_ask_bench_words(posting_ask_audit_bench_ref(), posting_ask_audit_state_words,
                                        sizeof posting_ask_audit_state_words));
    CHECK_EQ_STR(test, posting_ask_audit_state_words, want);
}

static void posting_ask_audit_state_refuse_quoted(ctest_t *test, const uint8_t hash[EDITORIAL_HASH_BYTES],
                                                  uint8_t reason, const char *want) {
    char args[160];
    char hash_hex[65];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = args};
    const char *post_hex = reason == POSTING_REASON_RESTRICTED_TERM ? "10000000000000000000000000000001"
                                                                    : "10000000000000000000000000000002";
    posting_ask_audit_hash_hex(hash, hash_hex);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}", post_hex, hash_hex);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, reason);
    posting_ask_audit_state_check_quote(test, want);
}

static void t_posting_ask_audit_approve_rules_refused(ctest_t *test) {
    static const uint8_t term[] = {'b', 'a', 'n', 'n', 'e', 'd'};
    char args[160];
    char hash_hex[65];
    uint8_t hash_one[EDITORIAL_HASH_BYTES];
    uint8_t hash_two[EDITORIAL_HASH_BYTES];
    uint8_t hash_three[EDITORIAL_HASH_BYTES];
    rules_cadence_set cadence = {.channel = 1u, .forbid_prices = 1u};
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_state_open(test);
    CHECK_EQ_U64(test, rules_apply_term_add(posting_ask_bench_rules(), term, 6u), 0u);
    CHECK_EQ_U64(test, rules_apply_cadence(posting_ask_bench_rules(), &cadence), 0u);
    posting_ask_audit_state_seed(test, 1u, "has banned word", hash_one);
    posting_ask_audit_state_seed(test, 2u, "entry 25 EUR", hash_two);
    posting_ask_audit_state_seed(test, 3u, "bad \xFF byte", hash_three);
    posting_ask_audit_snapshot();
    posting_ask_audit_state_refuse_quoted(
        test, hash_one, POSTING_REASON_RESTRICTED_TERM,
        "Refused: the text contains \"banned\", a word from the club's list. Change it, or remove the word with "
        "posting_rule_set with kind term_remove.");
    posting_ask_audit_state_refuse_quoted(
        test, hash_two, POSTING_REASON_FORBIDDEN_PRICE,
        "Refused: the text contains \"25 EUR\", and this channel takes no prices. Change it.");
    posting_ask_audit_hash_hex(hash_three, hash_hex);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"10000000000000000000000000000003\",\"content_hash\":\"%s\"}", hash_hex);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_INVALID_UTF8);
}

static void t_posting_ask_audit_approve_rules_bad_rule_fallback(ctest_t *test) {
    char args[160];
    char hash_hex[65];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", hash);
    posting_ask_bench_posts()->entries[0].channel = 0u;
    posting_ask_audit_hash_hex(hash, hash_hex);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"10000000000000000000000000000001\",\"content_hash\":\"%s\"}", hash_hex);
    posting_ask_audit_snapshot();
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_RULE);
}

static void t_posting_ask_audit_period_out_of_period_before_refused(ctest_t *test) {
    uint8_t hash[EDITORIAL_HASH_BYTES];
    size_t used;
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE_PERIOD, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = posting_ask_audit_state_json};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", hash);
    posting_ask_bench_posts()->entries[0].event_start_utc = POSTING_ASK_BENCH_START_UTC + 99;
    used = (size_t)snprintf(posting_ask_audit_state_json, sizeof posting_ask_audit_state_json,
                            "{\"from_utc\":%lld,\"to_utc\":%lld,\"items\":[",
                            (long long)(POSTING_ASK_BENCH_START_UTC + 100),
                            (long long)(POSTING_ASK_BENCH_START_UTC + 200));
    used = posting_ask_audit_state_add_pair(used, 1u, hash, false);
    (void)snprintf(posting_ask_audit_state_json + used, sizeof posting_ask_audit_state_json - used, "]}");
    posting_ask_audit_snapshot();
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_OUT_OF_PERIOD);
}

static void t_posting_ask_audit_period_out_of_period_after_refused(ctest_t *test) {
    uint8_t hash[EDITORIAL_HASH_BYTES];
    size_t used;
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE_PERIOD, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = posting_ask_audit_state_json};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", hash);
    posting_ask_bench_posts()->entries[0].event_start_utc = POSTING_ASK_BENCH_START_UTC + 201;
    used = (size_t)snprintf(posting_ask_audit_state_json, sizeof posting_ask_audit_state_json,
                            "{\"from_utc\":%lld,\"to_utc\":%lld,\"items\":[",
                            (long long)(POSTING_ASK_BENCH_START_UTC + 100),
                            (long long)(POSTING_ASK_BENCH_START_UTC + 200));
    used = posting_ask_audit_state_add_pair(used, 1u, hash, false);
    (void)snprintf(posting_ask_audit_state_json + used, sizeof posting_ask_audit_state_json - used, "]}");
    posting_ask_audit_snapshot();
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_OUT_OF_PERIOD);
}

static void t_posting_ask_audit_period_inclusive_bounds(ctest_t *test) {
    uint8_t hash_one[EDITORIAL_HASH_BYTES];
    uint8_t hash_two[EDITORIAL_HASH_BYTES];
    size_t used;
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE_PERIOD, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = posting_ask_audit_state_json};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft one", hash_one);
    posting_ask_audit_state_seed(test, 2u, "Draft two", hash_two);
    posting_ask_bench_posts()->entries[0].event_start_utc = POSTING_ASK_BENCH_START_UTC + 100;
    posting_ask_bench_posts()->entries[1].event_start_utc = POSTING_ASK_BENCH_START_UTC + 200;
    used = (size_t)snprintf(posting_ask_audit_state_json, sizeof posting_ask_audit_state_json,
                            "{\"from_utc\":%lld,\"to_utc\":%lld,\"items\":[",
                            (long long)(POSTING_ASK_BENCH_START_UTC + 100),
                            (long long)(POSTING_ASK_BENCH_START_UTC + 200));
    used = posting_ask_audit_state_add_pair(used, 1u, hash_one, false);
    used = posting_ask_audit_state_add_pair(used, 2u, hash_two, true);
    (void)snprintf(posting_ask_audit_state_json + used, sizeof posting_ask_audit_state_json - used, "]}");
    posting_ask_audit_snapshot();
    posting_ask_audit_run(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->outcome, POSTING_OUTCOME_OK);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 2u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->refused_count, 0u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->reason, POSTING_REASON_OK);
    CHECK_EQ_U64(test, posting_ask_audit_audit()->outcome, POSTING_AUDIT_ALLOWED);
    CHECK_EQ_U64(test, posting_ask_audit_audit()->reason, POSTING_REASON_OK);
}

static void t_posting_ask_audit_finding_blind_approval_unlisted(ctest_t *test) {
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE_PERIOD, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = posting_ask_audit_state_json};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Unlisted draft", hash);
    (void)snprintf(posting_ask_audit_state_json, sizeof posting_ask_audit_state_json,
                   "{\"from_utc\":%lld,\"to_utc\":%lld,\"items\":[]}",
                   (long long)POSTING_ASK_BENCH_START_UTC, (long long)(POSTING_ASK_BENCH_START_UTC + 1000));
    posting_ask_audit_snapshot();
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 1u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 0u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->refused_count, 0u);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_APPROVE_WANTED), 0u);
}

static void t_posting_ask_audit_reject_state_refused(ctest_t *test) {
    static const uint8_t bad_states[] = {EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_APPROVED_STATE,
                                         EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_POST_REJECTED_STATE,
                                         EDITORIAL_POST_WITHDRAWN_STATE};
    posting_ask_audit_call call = {.tool = POSTING_TOOL_REJECT, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000001\"}"};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", NULL);
    for (uint32_t idx = 0u; idx < sizeof bad_states / sizeof bad_states[0]; idx++) {
        posting_ask_bench_posts()->entries[0].state = bad_states[idx];
        posting_ask_audit_snapshot();
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_TRANSITION);
    }
}

static void t_posting_ask_audit_withdraw_state_refused(ctest_t *test) {
    static const uint8_t bad_states[] = {EDITORIAL_POST_REJECTED_STATE, EDITORIAL_POST_WITHDRAWN_STATE};
    posting_ask_audit_call call = {.tool = POSTING_TOOL_WITHDRAW, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000001\"}"};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", NULL);
    for (uint32_t idx = 0u; idx < sizeof bad_states / sizeof bad_states[0]; idx++) {
        posting_ask_bench_posts()->entries[0].state = bad_states[idx];
        posting_ask_audit_snapshot();
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_TRANSITION);
    }
}

static void t_posting_ask_audit_finding_withdraw_withdrawn_live_pub(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_WITHDRAW, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000001\",\"reason_code\":1}"};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", NULL);
    posting_ask_bench_id(post_id, 0x10u, 1u);
    posting_ask_bench_id(pub_id, 0x30u, 1u);
    posting_ask_bench_posts()->entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    posting_ask_bench_pubs()->records[0] = (publications_record){.state = EDITORIAL_PUB_LIVE_STATE,
                                                                 .channel = 1u};
    memcpy(posting_ask_bench_pubs()->records[0].post_id, post_id, EDITORIAL_ID_BYTES);
    memcpy(posting_ask_bench_pubs()->records[0].pub_id, pub_id, EDITORIAL_ID_BYTES);
    posting_ask_bench_pubs()->count = 1u;
    posting_ask_audit_snapshot();
    posting_ask_audit_run(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->outcome, POSTING_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->reason, POSTING_REASON_BAD_TRANSITION);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_PUB_FOLLOW_CLOSED), 0u);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_WITHDRAW_WANTED), 0u);
}

static void t_posting_ask_audit_schedule_state_refused(ctest_t *test) {
    static const uint8_t bad_states[] = {EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_REJECTED_STATE,
                                         EDITORIAL_POST_WITHDRAWN_STATE};
    posting_ask_audit_call call = {.tool = POSTING_TOOL_SCHEDULE, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1}"};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", NULL);
    for (uint32_t idx = 0u; idx < sizeof bad_states / sizeof bad_states[0]; idx++) {
        posting_ask_bench_posts()->entries[0].state = bad_states[idx];
        posting_ask_audit_snapshot();
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_TRANSITION);
    }
}

static void t_posting_ask_audit_schedule_channel_refused(ctest_t *test) {
    static const uint8_t bad_channels[] = {0u, 17u, 255u};
    posting_ask_audit_call call = {.tool = POSTING_TOOL_SCHEDULE, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1}"};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", NULL);
    for (uint32_t idx = 0u; idx < sizeof bad_channels / sizeof bad_channels[0]; idx++) {
        posting_ask_bench_posts()->entries[0].channel = bad_channels[idx];
        posting_ask_audit_snapshot();
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_CHANNEL);
    }
}

static void t_posting_ask_audit_period_quotes_each_finding(ctest_t *test) {
    static const uint8_t term[] = {'b', 'a', 'n', 'n', 'e', 'd'};
    uint8_t hash_one[EDITORIAL_HASH_BYTES];
    uint8_t hash_two[EDITORIAL_HASH_BYTES];
    rules_cadence_set cadence = {.channel = 1u, .forbid_prices = 1u};
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE_PERIOD, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = posting_ask_audit_state_json};
    size_t used;
    posting_ask_audit_state_open(test);
    CHECK_EQ_U64(test, rules_apply_term_add(posting_ask_bench_rules(), term, 6u), 0u);
    CHECK_EQ_U64(test, rules_apply_cadence(posting_ask_bench_rules(), &cadence), 0u);
    posting_ask_audit_state_seed(test, 1u, "has banned word", hash_one);
    posting_ask_audit_state_seed(test, 2u, "entry 25 EUR", hash_two);
    used = (size_t)snprintf(posting_ask_audit_state_json, sizeof posting_ask_audit_state_json,
                            "{\"from_utc\":%lld,\"to_utc\":%lld,\"items\":[",
                            (long long)POSTING_ASK_BENCH_START_UTC, (long long)(POSTING_ASK_BENCH_START_UTC + 1000));
    used = posting_ask_audit_state_add_pair(used, 1u, hash_one, false);
    used = posting_ask_audit_state_add_pair(used, 2u, hash_two, true);
    (void)snprintf(posting_ask_audit_state_json + used, sizeof posting_ask_audit_state_json - used, "]}");
    posting_ask_audit_snapshot();
    posting_ask_audit_run(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->refused_count, 2u);
    posting_ask_audit_state_check_quote(
        test, "10000000000000000000000000000001 0 45 banned\n"
              "10000000000000000000000000000002 0 46 25 EUR\n");
}

static void t_posting_ask_audit_schedule_approval_refused(ctest_t *test) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_SCHEDULE, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1}"};
    posting_ask_audit_state_open(test);
    posting_ask_audit_state_seed(test, 1u, "Draft body", NULL);
    posting_ask_bench_posts()->entries[0].state = EDITORIAL_POST_APPROVED_STATE;
    posting_ask_audit_snapshot();
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_RULE);
}

CTEST_SUITE("posting_ask_audit_state",
            {"edit_target_state_refused", t_posting_ask_audit_edit_target_state_refused},
            {"edit_target_allowed_states", t_posting_ask_audit_edit_target_allowed_states},
            {"edit_target_revision_max_refused", t_posting_ask_audit_edit_target_revision_max_refused},
            {"edit_corrupted_channel_refused", t_posting_ask_audit_edit_corrupted_channel_refused},
            {"edit_corrupted_images_refused", t_posting_ask_audit_edit_corrupted_images_refused},
            {"edit_corrupted_brand_refused", t_posting_ask_audit_edit_corrupted_brand_refused},
            {"approve_state_refused", t_posting_ask_audit_approve_state_refused},
            {"approve_stale_hash_refused", t_posting_ask_audit_approve_stale_hash_refused},
            {"approve_cut_field_refused", t_posting_ask_audit_approve_cut_field_refused},
            {"approve_rules_refused", t_posting_ask_audit_approve_rules_refused},
            {"approve_rules_bad_rule_fallback", t_posting_ask_audit_approve_rules_bad_rule_fallback},
            {"period_out_of_period_before_refused", t_posting_ask_audit_period_out_of_period_before_refused},
            {"period_out_of_period_after_refused", t_posting_ask_audit_period_out_of_period_after_refused},
            {"period_inclusive_bounds", t_posting_ask_audit_period_inclusive_bounds},
            {"period_quotes_each_finding", t_posting_ask_audit_period_quotes_each_finding},
            {"finding_blind_approval_unlisted", t_posting_ask_audit_finding_blind_approval_unlisted},
            {"reject_state_refused", t_posting_ask_audit_reject_state_refused},
            {"withdraw_state_refused", t_posting_ask_audit_withdraw_state_refused},
            {"finding_withdraw_withdrawn_live_pub", t_posting_ask_audit_finding_withdraw_withdrawn_live_pub},
            {"schedule_state_refused", t_posting_ask_audit_schedule_state_refused},
            {"schedule_channel_refused", t_posting_ask_audit_schedule_channel_refused},
            {"schedule_approval_refused", t_posting_ask_audit_schedule_approval_refused})
