#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "manual_ask_audit_helpers.h"

static manual_ask_bench manual_ask_audit_posted_bench;
static char manual_ask_audit_posted_args_buf[ASSIST_URL_MAX + 256];
static const manual_ask_audit_expect manual_ask_audit_posted_bad_args = {
    .reply = "invalid_argument", .outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_BAD_ARGS
};

static const char *manual_ask_audit_posted_args(const uint8_t pub_id[ASSIST_ID_BYTES], const char *url,
                                                const char *checked) {
    char hex[33];
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, hex);
    if (checked == NULL) {
        (void)snprintf(manual_ask_audit_posted_args_buf, sizeof manual_ask_audit_posted_args_buf,
                       "{\"pub_id\":\"%s\",\"url\":\"%s\"}", hex, url);
    } else {
        (void)snprintf(manual_ask_audit_posted_args_buf, sizeof manual_ask_audit_posted_args_buf,
                       "{\"pub_id\":\"%s\",\"url\":\"%s\",\"checklist_checked\":%s}", hex, url, checked);
    }
    return manual_ask_audit_posted_args_buf;
}

static bool manual_ask_audit_posted_seed(uint8_t pub_id[ASSIST_ID_BYTES], uint8_t post_id[ASSIST_ID_BYTES]) {
    manual_ask_bench_pack_spec spec = {.num = 12u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000300, .text = "Body", .site_name = "board"};
    return manual_ask_bench_seed_pack(&spec, pub_id, post_id);
}

static void manual_ask_audit_posted_refuse(ctest_t *test, const char *args,
                                           const manual_ask_audit_expect *spec) {
    manual_ask_bench_call call = {.tool = 10u, .caller = CALL_CALLER_PERSON,
                                  .person = MANUAL_ASK_BENCH_EDITOR, .args = args};
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_posted_bench, &call, spec);
}

static void manual_ask_audit_posted_allow(ctest_t *test, const char *args, const manual_ask_audit_expect *spec) {
    manual_ask_bench_call call = {.tool = 10u, .caller = CALL_CALLER_PERSON,
                                  .person = MANUAL_ASK_BENCH_EDITOR, .args = args};
    manual_ask_audit_helpers_check_allowed(test, &manual_ask_audit_posted_bench, &call, spec);
}

static void t_manual_ask_audit_posted_missing_pub_id_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test, "{\"url\":\"https://board.example/p\"}",
                                   &manual_ask_audit_posted_bad_args);
}

static void t_manual_ask_audit_posted_missing_url_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"checklist_checked\":true}",
        &manual_ask_audit_posted_bad_args);
}

static void t_manual_ask_audit_posted_missing_checklist_checked_accepted(ctest_t *test) {
    manual_ask_audit_expect spec = {.outputs = 3u, .outcome = ASSIST_AUDIT_ALLOWED, .reason = MANUAL_ASK_REASON_OK};
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    CHECK(test, manual_ask_audit_posted_seed(pub_id, post_id));
    manual_ask_audit_posted_allow(test, manual_ask_audit_posted_args(pub_id, "https://board.example/p", NULL),
                                  &spec);
    CHECK(test, strstr(manual_ask_audit_posted_bench.reply_text, "\"duplicate\":false") != NULL);
}

static void t_manual_ask_audit_posted_pub_id_wrong_type_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test, "{\"pub_id\":7,\"url\":\"https://board.example/p\"}",
                                   &manual_ask_audit_posted_bad_args);
}

static void t_manual_ask_audit_posted_url_wrong_type_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test, "{\"pub_id\":\"11111111111111111111111111111111\",\"url\":7}",
                                   &manual_ask_audit_posted_bad_args);
}

static void t_manual_ask_audit_posted_checklist_wrong_type_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"url\":\"https://board.example/p\","
        "\"checklist_checked\":1}", &manual_ask_audit_posted_bad_args);
}

static void t_manual_ask_audit_posted_duplicate_pub_id_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"pub_id\":\"22222222222222222222222222222222\","
        "\"url\":\"https://board.example/p\"}", &manual_ask_audit_posted_bad_args);
}

static void t_manual_ask_audit_posted_duplicate_url_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"url\":\"https://a.example/1\","
        "\"url\":\"https://a.example/2\"}", &manual_ask_audit_posted_bad_args);
}

static void t_manual_ask_audit_posted_duplicate_checklist_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"url\":\"https://a.example/1\","
        "\"checklist_checked\":true,\"checklist_checked\":false}", &manual_ask_audit_posted_bad_args);
}

static void t_manual_ask_audit_posted_unknown_key_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"url\":\"https://a.example/1\",\"other\":1}",
        &manual_ask_audit_posted_bad_args);
}

static void t_manual_ask_audit_posted_invalid_json_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test, "{\"pub_id\":", &manual_ask_audit_posted_bad_args);
}

static void t_manual_ask_audit_posted_non_object_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test, "[]", &manual_ask_audit_posted_bad_args);
}

static void t_manual_ask_audit_posted_checklist_unchecked_refused(ctest_t *test) {
    manual_ask_audit_expect spec = {.reply = "checklist_unchecked", .outcome = ASSIST_AUDIT_INVALID,
                                    .reason = MANUAL_ASK_REASON_CHECKLIST};
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\",\"url\":\"https://a.example/1\","
        "\"checklist_checked\":false}", &spec);
}

static void t_manual_ask_audit_posted_not_found_refused(ctest_t *test) {
    manual_ask_audit_expect spec = {.reply = "not_found", .outcome = ASSIST_AUDIT_NOT_FOUND,
                                    .reason = MANUAL_ASK_REASON_NOT_FOUND};
    static const uint8_t pub_id[ASSIST_ID_BYTES] = {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
                                                    1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    manual_ask_audit_posted_refuse(test, manual_ask_audit_posted_args(pub_id, "https://board.example/p", "true"),
                                   &spec);
}

static void t_manual_ask_audit_posted_already_posted_refused(ctest_t *test) {
    manual_ask_audit_expect spec = {.reply = "already_posted", .outcome = ASSIST_AUDIT_REFUSED,
                                    .reason = MANUAL_ASK_REASON_CONFLICT};
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    CHECK(test, manual_ask_audit_posted_seed(pub_id, post_id));
    CHECK(test, manual_ask_audit_seed_link(pub_id, 6u, "https://board.example/1"));
    manual_ask_audit_posted_refuse(test, manual_ask_audit_posted_args(pub_id, "https://board.example/2", "true"),
                                   &spec);
}

static void t_manual_ask_audit_posted_duplicate_refused(ctest_t *test) {
    manual_ask_audit_expect spec = {.outputs = 2u, .outcome = ASSIST_AUDIT_ALLOWED,
                                    .reason = MANUAL_ASK_REASON_REPEAT_OK};
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    CHECK(test, manual_ask_audit_posted_seed(pub_id, post_id));
    CHECK(test, manual_ask_audit_seed_link(pub_id, 6u, "https://board.example/1"));
    manual_ask_audit_posted_allow(test, manual_ask_audit_posted_args(pub_id, "https://board.example/1", "true"),
                                  &spec);
    CHECK(test, strstr(manual_ask_audit_posted_bench.reply_text, "\"duplicate\":true") != NULL);
}

static void t_manual_ask_audit_posted_on_closed_pack_refused(ctest_t *test) {
    manual_ask_audit_expect spec = {.reply = "already_closed", .outcome = ASSIST_AUDIT_REFUSED,
                                    .reason = MANUAL_ASK_REASON_CONFLICT};
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_posted_bench));
    CHECK(test, manual_ask_audit_posted_seed(pub_id, post_id));
    CHECK(test, manual_ask_audit_seed_closed(pub_id, 6u, 2u));
    manual_ask_audit_posted_refuse(test, manual_ask_audit_posted_args(pub_id, "https://board.example/p", "true"),
                                   &spec);
}

CTEST_SUITE("manual_ask_audit_posted",
            {"missing_pub_id_refused", t_manual_ask_audit_posted_missing_pub_id_refused},
            {"missing_url_refused", t_manual_ask_audit_posted_missing_url_refused},
            {"missing_checklist_checked_accepted", t_manual_ask_audit_posted_missing_checklist_checked_accepted},
            {"pub_id_wrong_type_refused", t_manual_ask_audit_posted_pub_id_wrong_type_refused},
            {"url_wrong_type_refused", t_manual_ask_audit_posted_url_wrong_type_refused},
            {"checklist_wrong_type_refused", t_manual_ask_audit_posted_checklist_wrong_type_refused},
            {"duplicate_pub_id_refused", t_manual_ask_audit_posted_duplicate_pub_id_refused},
            {"duplicate_url_refused", t_manual_ask_audit_posted_duplicate_url_refused},
            {"duplicate_checklist_refused", t_manual_ask_audit_posted_duplicate_checklist_refused},
            {"unknown_key_refused", t_manual_ask_audit_posted_unknown_key_refused},
            {"invalid_json_refused", t_manual_ask_audit_posted_invalid_json_refused},
            {"non_object_refused", t_manual_ask_audit_posted_non_object_refused},
            {"checklist_unchecked_refused", t_manual_ask_audit_posted_checklist_unchecked_refused},
            {"not_found_refused", t_manual_ask_audit_posted_not_found_refused},
            {"already_posted_refused", t_manual_ask_audit_posted_already_posted_refused},
            {"duplicate_refused", t_manual_ask_audit_posted_duplicate_refused},
            {"on_closed_pack_refused", t_manual_ask_audit_posted_on_closed_pack_refused})
