#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

static mail_link_bench mail_link_audit_unlink_args_bench;
static char mail_link_audit_unlink_args_reply[512];
static char mail_link_audit_unlink_args_json[512];
static char mail_link_audit_unlink_args_hex[33];
static uint8_t mail_link_audit_unlink_args_thread[MAIL_ID_BYTES];

static const char *const mail_link_audit_unlink_args_invalid_thread = "Refused: invalid thread_id.\n";
static const char *const mail_link_audit_unlink_args_bad_confirm =
    "Refused: confirm must match 'unlink thread <thread_id>'.\n";

static bool mail_link_audit_unlink_args_seed(uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_link_msg_spec msg = {.channel = 1, .msg_tag = 0x11, .thread_tag = 0x21, .out_thread = thread_id};
    if (!mail_link_bench_open(&mail_link_audit_unlink_args_bench)) return false;
    if (!mail_link_bench_seed_owner(&mail_link_audit_unlink_args_bench, "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_unlink_args_bench, 1, "Owner One",
                                    "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_unlink_args_bench, 2, "Guest Two",
                                    "guest-fake@example.invalid")) return false;
    if (!mail_link_bench_receive(&mail_link_audit_unlink_args_bench, &msg)) return false;
    memcpy(mail_link_audit_unlink_args_thread, thread_id, MAIL_ID_BYTES);
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, mail_link_audit_unlink_args_hex);
    return true;
}

static void mail_link_audit_unlink_args_expect_refused(ctest_t *test, const char *args, const char *want,
                                                       uint64_t outcome) {
    mail_link_call_spec spec = {.caller = 1U, .person = 1U, .tool = 18U, .args_json = args};
    call_reply fixed;
    mail_link_viewed viewed;
    CHECK(test, mail_link_bench_call(&mail_link_audit_unlink_args_bench, &spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_unlink_args_reply,
                                           sizeof mail_link_audit_unlink_args_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, mail_link_audit_unlink_args_reply, want);
    CHECK(test, mail_link_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.action, 2);
    CHECK_EQ_U64(test, viewed.outcome, outcome);
    CHECK_EQ_U64(test, mail_link_bench_linked_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(),
                                                   mail_link_audit_unlink_args_thread), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
}

static void mail_link_audit_unlink_args_refuses_malformed_json(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test, "{", "Invalid: malformed JSON arguments.\n", 4U);
}

static void mail_link_audit_unlink_args_refuses_non_object_json(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test, "[]", "Invalid: malformed JSON arguments.\n", 4U);
}

static void mail_link_audit_unlink_args_refuses_unknown_argument(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test, "{\"bogus\":1}",
                                               "Invalid: unknown or duplicate argument.\n", 4U);
}

static void mail_link_audit_unlink_args_refuses_duplicate_arguments(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    snprintf(mail_link_audit_unlink_args_json, sizeof mail_link_audit_unlink_args_json,
             "{\"thread_id\":\"%s\",\"thread_id\":\"%s\",\"confirm\":\"x\"}",
             mail_link_audit_unlink_args_hex, mail_link_audit_unlink_args_hex);
    mail_link_audit_unlink_args_expect_refused(test, mail_link_audit_unlink_args_json,
                                               "Invalid: malformed JSON arguments.\n", 4U);
    snprintf(mail_link_audit_unlink_args_json, sizeof mail_link_audit_unlink_args_json,
             "{\"thread_id\":\"%s\",\"confirm\":\"x\",\"confirm\":\"y\"}",
             mail_link_audit_unlink_args_hex);
    mail_link_audit_unlink_args_expect_refused(test, mail_link_audit_unlink_args_json,
                                               "Invalid: malformed JSON arguments.\n", 4U);
}

static void mail_link_audit_unlink_args_refuses_missing_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test, "{\"confirm\":\"x\"}",
                                               mail_link_audit_unlink_args_invalid_thread, 4U);
}

static void mail_link_audit_unlink_args_refuses_wrong_type_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test, "{\"thread_id\":7,\"confirm\":\"x\"}",
                                               mail_link_audit_unlink_args_invalid_thread, 4U);
}

static void mail_link_audit_unlink_args_refuses_31_char_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test,
        "{\"thread_id\":\"0123456789abcdef0123456789abcde\",\"confirm\":\"x\"}",
        mail_link_audit_unlink_args_invalid_thread, 4U);
}

static void mail_link_audit_unlink_args_refuses_33_char_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test,
        "{\"thread_id\":\"0123456789abcdef0123456789abcdef0\",\"confirm\":\"x\"}",
        mail_link_audit_unlink_args_invalid_thread, 4U);
}

static void mail_link_audit_unlink_args_refuses_upper_case_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test,
        "{\"thread_id\":\"ABCDEF0123456789ABCDEF0123456789\",\"confirm\":\"x\"}",
        mail_link_audit_unlink_args_invalid_thread, 4U);
}

static void mail_link_audit_unlink_args_refuses_non_hex_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test,
        "{\"thread_id\":\"gggggggggggggggggggggggggggggggg\",\"confirm\":\"x\"}",
        mail_link_audit_unlink_args_invalid_thread, 4U);
}

static void mail_link_audit_unlink_args_refuses_zero_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test,
        "{\"thread_id\":\"00000000000000000000000000000000\",\"confirm\":\"x\"}",
        mail_link_audit_unlink_args_invalid_thread, 4U);
}

static void mail_link_audit_unlink_args_refuses_missing_confirm(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    snprintf(mail_link_audit_unlink_args_json, sizeof mail_link_audit_unlink_args_json,
             "{\"thread_id\":\"%s\"}", mail_link_audit_unlink_args_hex);
    mail_link_audit_unlink_args_expect_refused(test, mail_link_audit_unlink_args_json,
                                               mail_link_audit_unlink_args_bad_confirm, 4U);
}

static void mail_link_audit_unlink_args_refuses_wrong_type_confirm(ctest_t *test) {
    static const char *const values[] = {"7", "true", "null", "[]", "{}"};
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        snprintf(mail_link_audit_unlink_args_json, sizeof mail_link_audit_unlink_args_json,
                 "{\"thread_id\":\"%s\",\"confirm\":%s}",
                 mail_link_audit_unlink_args_hex, values[index]);
        mail_link_audit_unlink_args_expect_refused(test, mail_link_audit_unlink_args_json,
                                                   mail_link_audit_unlink_args_bad_confirm, 4U);
    }
}

static void mail_link_audit_unlink_args_refuses_case_difference(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    snprintf(mail_link_audit_unlink_args_json, sizeof mail_link_audit_unlink_args_json,
             "{\"thread_id\":\"%s\",\"confirm\":\"Unlink thread %s\"}",
             mail_link_audit_unlink_args_hex, mail_link_audit_unlink_args_hex);
    mail_link_audit_unlink_args_expect_refused(test, mail_link_audit_unlink_args_json,
                                               mail_link_audit_unlink_args_bad_confirm, 4U);
}

static void mail_link_audit_unlink_args_refuses_one_char_difference(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    snprintf(mail_link_audit_unlink_args_json, sizeof mail_link_audit_unlink_args_json,
             "{\"thread_id\":\"%s\",\"confirm\":\"unlInk thread %s\"}",
             mail_link_audit_unlink_args_hex, mail_link_audit_unlink_args_hex);
    mail_link_audit_unlink_args_expect_refused(test, mail_link_audit_unlink_args_json,
                                               mail_link_audit_unlink_args_bad_confirm, 4U);
}

static void mail_link_audit_unlink_args_refuses_trailing_space(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    snprintf(mail_link_audit_unlink_args_json, sizeof mail_link_audit_unlink_args_json,
             "{\"thread_id\":\"%s\",\"confirm\":\"unlink thread %s \"}",
             mail_link_audit_unlink_args_hex, mail_link_audit_unlink_args_hex);
    mail_link_audit_unlink_args_expect_refused(test, mail_link_audit_unlink_args_json,
                                               mail_link_audit_unlink_args_bad_confirm, 4U);
}

static void mail_link_audit_unlink_args_refuses_other_thread(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    snprintf(mail_link_audit_unlink_args_json, sizeof mail_link_audit_unlink_args_json,
             "{\"thread_id\":\"%s\",\"confirm\":\"unlink thread %s\"}",
             mail_link_audit_unlink_args_hex, "0123456789abcdef0123456789abcdef");
    mail_link_audit_unlink_args_expect_refused(test, mail_link_audit_unlink_args_json,
                                               mail_link_audit_unlink_args_bad_confirm, 4U);
}

static void mail_link_audit_unlink_args_refuses_before_missing_thread(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test,
        "{\"thread_id\":\"0123456789abcdef0123456789abcdef\","
        "\"confirm\":\"unlink thread 0123456789abcdef0123456789abcdef \"}",
        mail_link_audit_unlink_args_bad_confirm, 4U);
}

static void mail_link_audit_unlink_args_refuses_missing_thread_not_found(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    mail_link_audit_unlink_args_expect_refused(test,
        "{\"thread_id\":\"0123456789abcdef0123456789abcdef\","
        "\"confirm\":\"unlink thread 0123456789abcdef0123456789abcdef\"}",
        "Not found: no such thread.\n", 3U);
}

static void mail_link_audit_unlink_args_reports_unlinked_thread_unchanged(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_link_call_spec spec = {.caller = 1U, .person = 1U, .tool = 18U,
                                .args_json = mail_link_audit_unlink_args_json};
    call_reply fixed;
    mail_link_viewed viewed;
    CHECK(test, mail_link_audit_unlink_args_seed(thread_id));
    snprintf(mail_link_audit_unlink_args_json, sizeof mail_link_audit_unlink_args_json,
             "{\"thread_id\":\"%s\",\"confirm\":\"unlink thread %s\"}",
             mail_link_audit_unlink_args_hex, mail_link_audit_unlink_args_hex);
    CHECK(test, mail_link_bench_call(&mail_link_audit_unlink_args_bench, &spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_unlink_args_reply,
                                           sizeof mail_link_audit_unlink_args_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_STR(test, mail_link_audit_unlink_args_reply,
                 "Unchanged: thread is not linked to a person.\n");
    CHECK(test, mail_link_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.action, 2);
    CHECK_EQ_U64(test, viewed.outcome, 1);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 1);
}

CTEST_SUITE("mail_link_audit_unlink_args",
            {"refuses_malformed_json", mail_link_audit_unlink_args_refuses_malformed_json},
            {"refuses_non_object_json", mail_link_audit_unlink_args_refuses_non_object_json},
            {"refuses_unknown_argument", mail_link_audit_unlink_args_refuses_unknown_argument},
            {"refuses_duplicate_arguments", mail_link_audit_unlink_args_refuses_duplicate_arguments},
            {"refuses_missing_thread_id", mail_link_audit_unlink_args_refuses_missing_thread_id},
            {"refuses_wrong_type_thread_id", mail_link_audit_unlink_args_refuses_wrong_type_thread_id},
            {"refuses_31_char_thread_id", mail_link_audit_unlink_args_refuses_31_char_thread_id},
            {"refuses_33_char_thread_id", mail_link_audit_unlink_args_refuses_33_char_thread_id},
            {"refuses_upper_case_thread_id", mail_link_audit_unlink_args_refuses_upper_case_thread_id},
            {"refuses_non_hex_thread_id", mail_link_audit_unlink_args_refuses_non_hex_thread_id},
            {"refuses_zero_thread_id", mail_link_audit_unlink_args_refuses_zero_thread_id},
            {"refuses_missing_confirm", mail_link_audit_unlink_args_refuses_missing_confirm},
            {"refuses_wrong_type_confirm", mail_link_audit_unlink_args_refuses_wrong_type_confirm},
            {"refuses_case_difference", mail_link_audit_unlink_args_refuses_case_difference},
            {"refuses_one_char_difference", mail_link_audit_unlink_args_refuses_one_char_difference},
            {"refuses_trailing_space", mail_link_audit_unlink_args_refuses_trailing_space},
            {"refuses_other_thread", mail_link_audit_unlink_args_refuses_other_thread},
            {"refuses_before_missing_thread", mail_link_audit_unlink_args_refuses_before_missing_thread},
            {"refuses_missing_thread_not_found",
             mail_link_audit_unlink_args_refuses_missing_thread_not_found},
            {"reports_unlinked_thread_unchanged", mail_link_audit_unlink_args_reports_unlinked_thread_unchanged})
