#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "posting_ask_audit_kit.h"
#include "systems/posting/editorial/posting_view/posting_view.h"

static const char POSTING_ASK_AUDIT_ID_ONE[] = "10000000000000000000000000000001";
static char posting_ask_audit_audit_args[1024];

static void posting_ask_audit_audit_setup(ctest_t *test, uint8_t *post_hash, uint8_t *blob_hash) {
    posting_ask_bench_post_spec spec = {.num = 1u, .channel = 1u,
                                        .start_utc = POSTING_ASK_BENCH_START_UTC + 100, .text = "Original text"};
    const char *body = "seventeen bytes!!";
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    CHECK(test, posting_ask_bench_seed_post(&spec, post_hash));
    posting_ask_audit_put_blob(body, 17u, blob_hash);
    posting_ask_audit_snapshot();
}

static void t_posting_ask_audit_accepted_read_tools_audit(ctest_t *test) {
    uint8_t post_hash[EDITORIAL_HASH_BYTES];
    uint8_t blob_hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_WAITING, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{}"};
    posting_ask_audit_audit_setup(test, post_hash, blob_hash);
    posting_ask_audit_ok(test, &call);
    call.tool = POSTING_TOOL_SHOW;
    call.args = "{\"post_id\":\"10000000000000000000000000000001\"}";
    posting_ask_audit_ok(test, &call);
    call.tool = POSTING_TOOL_WHERE;
    call.args = "{\"event_id\":\"20000000000000000000000000000001\"}";
    posting_ask_audit_ok(test, &call);
    call.tool = POSTING_TOOL_ALERTS;
    call.args = "{}";
    posting_ask_audit_ok(test, &call);
    call.tool = POSTING_TOOL_WAITING_ALL;
    call.args = "{}";
    posting_ask_audit_ok(test, &call);
    call.tool = POSTING_TOOL_CLEAR;
    call.args = "{\"site_id\":23,\"stop_reason\":4}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_DESK_CLEARED), 1u);
}

static void t_posting_ask_audit_accepted_edit_approve_period_audit(ctest_t *test) {
    uint8_t post_hash[EDITORIAL_HASH_BYTES];
    uint8_t blob_hash[EDITORIAL_HASH_BYTES];
    char hash_hex[65];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = posting_ask_audit_audit_args};
    posting_ask_audit_audit_setup(test, post_hash, blob_hash);
    posting_ask_audit_hash_hex(blob_hash, hash_hex);
    (void)snprintf(posting_ask_audit_audit_args, sizeof posting_ask_audit_audit_args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":17}}",
                   POSTING_ASK_AUDIT_ID_ONE, hash_hex);
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_EDIT_WANTED), 1u);
    posting_ask_audit_hash_hex(post_hash, hash_hex);
    (void)snprintf(posting_ask_audit_audit_args, sizeof posting_ask_audit_audit_args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                   POSTING_ASK_AUDIT_ID_ONE, hash_hex);
    call.tool = POSTING_TOOL_APPROVE;
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_APPROVE_WANTED), 1u);
    (void)snprintf(posting_ask_audit_audit_args, sizeof posting_ask_audit_audit_args,
                   "{\"from_utc\":%lld,\"to_utc\":%lld,\"items\":[{\"post_id\":\"%s\",\"content_hash\":\"%s\"}]}",
                   (long long)(POSTING_ASK_BENCH_START_UTC + 50),
                   (long long)(POSTING_ASK_BENCH_START_UTC + 150), POSTING_ASK_AUDIT_ID_ONE, hash_hex);
    call.tool = POSTING_TOOL_APPROVE_PERIOD;
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 1u);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_APPROVE_WANTED), 1u);
}

static void t_posting_ask_audit_accepted_notes_schedule_audit(ctest_t *test) {
    uint8_t post_hash[EDITORIAL_HASH_BYTES];
    uint8_t blob_hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_REJECT, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000001\",\"reason_code\":2,\"note\":\"stop\"}"};
    posting_ask_audit_audit_setup(test, post_hash, blob_hash);
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_REJECT_WANTED), 1u);
    call.tool = POSTING_TOOL_WITHDRAW;
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_WITHDRAW_WANTED), 1u);
    posting_ask_bench_posts()->entries[0].state = EDITORIAL_POST_APPROVED_STATE;
    posting_ask_bench_posts()->entries[0].approver = 5u;
    memcpy(posting_ask_bench_posts()->entries[0].approved_hash, post_hash, EDITORIAL_HASH_BYTES);
    posting_ask_audit_snapshot();
    call.tool = POSTING_TOOL_SCHEDULE;
    call.args = "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1800000500}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_SCHEDULE_WANTED), 1u);
}

static void t_posting_ask_audit_refused_audit_fields(ctest_t *test) {
    uint8_t raw_id[EDITORIAL_ID_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000063\","
                                           "\"content_hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}"};
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    posting_ask_audit_snapshot();
    posting_ask_bench_id(raw_id, 0x10u, 99u);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
    CHECK_EQ_U64(test, posting_ask_audit_audit()->action, 3u);
    CHECK_EQ_U64(test, posting_ask_audit_audit()->person, 5u);
    CHECK_EQ_U64(test, posting_ask_audit_audit()->caller, 1u);
    CHECK_EQ_U64(test, posting_ask_audit_audit()->outcome, POSTING_AUDIT_NOT_FOUND);
    CHECK_EQ_U64(test, posting_ask_audit_audit()->reason, POSTING_REASON_POST_NOT_FOUND);
    CHECK_EQ_MEM(test, posting_ask_audit_audit()->post_id, EDITORIAL_ID_BYTES, raw_id, EDITORIAL_ID_BYTES);
    call.tool = POSTING_TOOL_CLEAR;
    call.caller = CALL_CALLER_READER;
    call.args = "{\"site_id\":1,\"reason\":1}";
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_CALLER_CLASS);
    CHECK_EQ_U64(test, posting_ask_audit_audit()->action, 21u);
    CHECK_EQ_U64(test, posting_ask_audit_audit()->outcome, POSTING_AUDIT_REFUSED);
    CHECK_EQ_U64(test, posting_ask_audit_audit()->reason, POSTING_REASON_CALLER_CLASS);
}

static void t_posting_ask_audit_readme_reason_rows_sentence(ctest_t *test) {
    for (uint8_t code = 0u; code <= POSTING_REASON_DESK_TOO_LONG; code++) {
        CHECK_EQ_STR(test, posting_view_reason_text(code), posting_ask_audit_reason_sentence(code));
    }
}

CTEST_SUITE("posting_ask_audit_audit",
            {"accepted_read_tools_audit", t_posting_ask_audit_accepted_read_tools_audit},
            {"accepted_edit_approve_period_audit", t_posting_ask_audit_accepted_edit_approve_period_audit},
            {"accepted_notes_schedule_audit", t_posting_ask_audit_accepted_notes_schedule_audit},
            {"refused_audit_fields", t_posting_ask_audit_refused_audit_fields},
            {"readme_reason_rows_sentence", t_posting_ask_audit_readme_reason_rows_sentence})
