#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "manual_ask_audit_helpers.h"

static manual_ask_bench manual_ask_audit_skip_bench;
static char manual_ask_audit_skip_args_buf[96];
static const manual_ask_audit_expect manual_ask_audit_skip_bad_args = {
    .reply = "invalid_argument", .outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_BAD_ARGS
};

static bool manual_ask_audit_skip_seed(uint8_t pub_id[ASSIST_ID_BYTES], uint8_t post_id[ASSIST_ID_BYTES]) {
    manual_ask_bench_pack_spec spec = {.num = 14u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000400, .text = "Body", .site_name = "board"};
    return manual_ask_bench_seed_pack(&spec, pub_id, post_id);
}

static const char *manual_ask_audit_skip_args(const uint8_t pub_id[ASSIST_ID_BYTES], uint8_t reason) {
    char hex[33];
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, hex);
    (void)snprintf(manual_ask_audit_skip_args_buf, sizeof manual_ask_audit_skip_args_buf,
                   "{\"pub_id\":\"%s\",\"close_reason\":%u}", hex, (unsigned)reason);
    return manual_ask_audit_skip_args_buf;
}

static void manual_ask_audit_skip_refuse(ctest_t *test, const char *args, const manual_ask_audit_expect *spec) {
    manual_ask_bench_call call = {.tool = 11u, .caller = CALL_CALLER_PERSON,
                                  .person = MANUAL_ASK_BENCH_EDITOR, .args = args};
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_skip_bench, &call, spec);
}

static void manual_ask_audit_skip_allow(ctest_t *test, const char *args) {
    manual_ask_audit_expect spec = {.outputs = 3u, .outcome = ASSIST_AUDIT_ALLOWED,
                                    .reason = MANUAL_ASK_REASON_OK};
    manual_ask_bench_call call = {.tool = 11u, .caller = CALL_CALLER_PERSON,
                                  .person = MANUAL_ASK_BENCH_EDITOR, .args = args};
    manual_ask_audit_helpers_check_allowed(test, &manual_ask_audit_skip_bench, &call, &spec);
}

static void t_manual_ask_audit_skip_missing_pub_id_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test, "{\"close_reason\":2}", &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_missing_close_reason_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test, "{\"pub_id\":\"11111111111111111111111111111111\"}",
                                 &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_pub_id_wrong_type_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test, "{\"pub_id\":7,\"close_reason\":2}", &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_close_reason_wrong_type_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":\"2\"}",
        &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_duplicate_pub_id_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"pub_id\":\"22222222222222222222222222222222\","
        "\"close_reason\":2}", &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_duplicate_close_reason_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":1,\"close_reason\":2}",
        &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_unknown_key_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":2,\"other\":1}",
        &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_invalid_json_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test, "{\"pub_id\":", &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_non_object_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test, "null", &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_close_reason_0_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":0}",
        &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_close_reason_6_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":6}",
        &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_close_reason_negative_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":-1}",
        &manual_ask_audit_skip_bad_args);
}

static void t_manual_ask_audit_skip_close_reason_1_accepted(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    assist_manual_closed closed = {0};
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    CHECK(test, manual_ask_audit_skip_seed(pub_id, post_id));
    manual_ask_audit_skip_allow(test, manual_ask_audit_skip_args(pub_id, 1u));
    CHECK(test, manual_ask_bench_closed(&manual_ask_audit_skip_bench, &closed));
    CHECK_EQ_U64(test, closed.reason, 1u);
    CHECK(test, strstr(manual_ask_audit_skip_bench.reply_text, "\"reason\":1") != NULL);
}

static void t_manual_ask_audit_skip_close_reason_5_accepted(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    assist_manual_closed closed = {0};
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    CHECK(test, manual_ask_audit_skip_seed(pub_id, post_id));
    manual_ask_audit_skip_allow(test, manual_ask_audit_skip_args(pub_id, 5u));
    CHECK(test, manual_ask_bench_closed(&manual_ask_audit_skip_bench, &closed));
    CHECK_EQ_U64(test, closed.reason, 5u);
    CHECK(test, strstr(manual_ask_audit_skip_bench.reply_text, "\"reason\":5") != NULL);
}

static void t_manual_ask_audit_skip_not_found_refused(ctest_t *test) {
    manual_ask_audit_expect spec = {.reply = "not_found", .outcome = ASSIST_AUDIT_NOT_FOUND,
                                    .reason = MANUAL_ASK_REASON_NOT_FOUND};
    static const uint8_t pub_id[ASSIST_ID_BYTES] = {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
                                                    1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    manual_ask_audit_skip_refuse(test, manual_ask_audit_skip_args(pub_id, 2u), &spec);
}

static void t_manual_ask_audit_skip_already_posted_refused(ctest_t *test) {
    manual_ask_audit_expect spec = {.reply = "already_posted", .outcome = ASSIST_AUDIT_REFUSED,
                                    .reason = MANUAL_ASK_REASON_CONFLICT};
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    CHECK(test, manual_ask_audit_skip_seed(pub_id, post_id));
    CHECK(test, manual_ask_audit_seed_link(pub_id, 6u, "https://board.example/1"));
    manual_ask_audit_skip_refuse(test, manual_ask_audit_skip_args(pub_id, 2u), &spec);
}

static void t_manual_ask_audit_skip_already_closed_refused(ctest_t *test) {
    manual_ask_audit_expect spec = {.reply = "already_closed", .outcome = ASSIST_AUDIT_REFUSED,
                                    .reason = MANUAL_ASK_REASON_CONFLICT};
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_skip_bench));
    CHECK(test, manual_ask_audit_skip_seed(pub_id, post_id));
    CHECK(test, manual_ask_audit_seed_closed(pub_id, 6u, 2u));
    manual_ask_audit_skip_refuse(test, manual_ask_audit_skip_args(pub_id, 2u), &spec);
}

CTEST_SUITE("manual_ask_audit_skip",
            {"missing_pub_id_refused", t_manual_ask_audit_skip_missing_pub_id_refused},
            {"missing_close_reason_refused", t_manual_ask_audit_skip_missing_close_reason_refused},
            {"pub_id_wrong_type_refused", t_manual_ask_audit_skip_pub_id_wrong_type_refused},
            {"close_reason_wrong_type_refused", t_manual_ask_audit_skip_close_reason_wrong_type_refused},
            {"duplicate_pub_id_refused", t_manual_ask_audit_skip_duplicate_pub_id_refused},
            {"duplicate_close_reason_refused", t_manual_ask_audit_skip_duplicate_close_reason_refused},
            {"unknown_key_refused", t_manual_ask_audit_skip_unknown_key_refused},
            {"invalid_json_refused", t_manual_ask_audit_skip_invalid_json_refused},
            {"non_object_refused", t_manual_ask_audit_skip_non_object_refused},
            {"close_reason_0_refused", t_manual_ask_audit_skip_close_reason_0_refused},
            {"close_reason_6_refused", t_manual_ask_audit_skip_close_reason_6_refused},
            {"close_reason_negative_refused", t_manual_ask_audit_skip_close_reason_negative_refused},
            {"close_reason_1_accepted", t_manual_ask_audit_skip_close_reason_1_accepted},
            {"close_reason_5_accepted", t_manual_ask_audit_skip_close_reason_5_accepted},
            {"not_found_refused", t_manual_ask_audit_skip_not_found_refused},
            {"already_posted_refused", t_manual_ask_audit_skip_already_posted_refused},
            {"already_closed_refused", t_manual_ask_audit_skip_already_closed_refused})
