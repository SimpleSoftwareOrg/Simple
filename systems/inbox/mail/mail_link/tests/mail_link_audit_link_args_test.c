#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

static mail_link_bench mail_link_audit_link_args_bench;
static char mail_link_audit_link_args_reply[512];
static char mail_link_audit_link_args_json[512];
static char mail_link_audit_link_args_hex[33];
static uint8_t mail_link_audit_link_args_thread[MAIL_ID_BYTES];

static bool mail_link_audit_link_args_seed(uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_link_msg_spec msg = {.channel = 1, .msg_tag = 0x11, .thread_tag = 0x21, .out_thread = thread_id};
    if (!mail_link_bench_open(&mail_link_audit_link_args_bench)) return false;
    if (!mail_link_bench_seed_owner(&mail_link_audit_link_args_bench, "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_link_args_bench, 1, "Owner One", "owner-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_link_args_bench, 2, "Guest Two", "guest-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_link_args_bench, 3, "Guest Three", "three-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_receive(&mail_link_audit_link_args_bench, &msg)) return false;
    memcpy(mail_link_audit_link_args_thread, thread_id, MAIL_ID_BYTES);
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, mail_link_audit_link_args_hex);
    return true;
}

static void mail_link_audit_link_args_build(const char *person_json, const char *reason_json,
                                            const char *confirm_json) {
    snprintf(mail_link_audit_link_args_json, sizeof mail_link_audit_link_args_json,
             "{\"thread_id\":\"%s\",\"person_id\":%s,\"reason\":%s,\"confirm\":%s}",
             mail_link_audit_link_args_hex, person_json, reason_json, confirm_json);
}

static void mail_link_audit_link_args_expect(ctest_t *test, const char *args, const char *want) {
    mail_link_call_spec spec = {.caller = 1U, .person = 1U, .tool = 17U, .args_json = args};
    call_reply fixed;
    mail_link_viewed viewed;
    CHECK(test, mail_link_bench_call(&mail_link_audit_link_args_bench, &spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_link_args_reply,
                                           sizeof mail_link_audit_link_args_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, mail_link_audit_link_args_reply, want);
    CHECK(test, mail_link_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.action, 1);
    CHECK_EQ_U64(test, viewed.outcome, 4);
    CHECK_EQ_U64(test, mail_link_bench_linked_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(),
                                                   mail_link_audit_link_args_thread), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
}

static const char *const mail_link_audit_link_args_invalid_thread =
    "Refused: invalid thread_id.\n";
static const char *const mail_link_audit_link_args_invalid_person =
    "Refused: invalid person_id.\n";
static const char *const mail_link_audit_link_args_bad_reason =
    "Refused: reason must be 1 to 128 bytes of plain UTF-8 without control characters.\n";

static void mail_link_audit_link_args_refuses_malformed_json(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_expect(test, "{", "Invalid: malformed JSON arguments.\n");
}

static void mail_link_audit_link_args_refuses_non_object_json(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_expect(test, "[]", "Invalid: malformed JSON arguments.\n");
}

static void mail_link_audit_link_args_refuses_invalid_utf8_json(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    snprintf(mail_link_audit_link_args_json, sizeof mail_link_audit_link_args_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"\xC3\x28\","
             "\"confirm\":\"x\"}", mail_link_audit_link_args_hex);
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     "Invalid: malformed JSON arguments.\n");
}

static void mail_link_audit_link_args_refuses_unknown_argument(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_expect(test, "{\"bogus\":1}",
                                     "Invalid: unknown or duplicate argument.\n");
}

static void mail_link_audit_link_args_refuses_duplicate_arguments(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    snprintf(mail_link_audit_link_args_json, sizeof mail_link_audit_link_args_json,
             "{\"thread_id\":\"%s\",\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\","
             "\"confirm\":\"x\"}", mail_link_audit_link_args_hex, mail_link_audit_link_args_hex);
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     "Invalid: malformed JSON arguments.\n");
    mail_link_audit_link_args_build("2,\"person_id\":3", "\"ok\"", "\"x\"");
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     "Invalid: malformed JSON arguments.\n");
    mail_link_audit_link_args_build("2", "\"ok\",\"reason\":\"again\"", "\"x\"");
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     "Invalid: malformed JSON arguments.\n");
    mail_link_audit_link_args_build("2", "\"ok\"", "\"x\",\"confirm\":\"y\"");
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     "Invalid: malformed JSON arguments.\n");
}

static void mail_link_audit_link_args_refuses_missing_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_expect(test, "{\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"x\"}",
                                     mail_link_audit_link_args_invalid_thread);
}

static void mail_link_audit_link_args_refuses_wrong_type_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_expect(test, "{\"thread_id\":7,\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"x\"}",
                                     mail_link_audit_link_args_invalid_thread);
}

static void mail_link_audit_link_args_refuses_31_char_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_expect(test,
        "{\"thread_id\":\"0123456789abcdef0123456789abcde\",\"person_id\":2,"
        "\"reason\":\"ok\",\"confirm\":\"x\"}", mail_link_audit_link_args_invalid_thread);
}

static void mail_link_audit_link_args_refuses_33_char_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_expect(test,
        "{\"thread_id\":\"0123456789abcdef0123456789abcdef0\",\"person_id\":2,"
        "\"reason\":\"ok\",\"confirm\":\"x\"}", mail_link_audit_link_args_invalid_thread);
}

static void mail_link_audit_link_args_refuses_upper_case_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_expect(test,
        "{\"thread_id\":\"ABCDEF0123456789ABCDEF0123456789\",\"person_id\":2,"
        "\"reason\":\"ok\",\"confirm\":\"x\"}", mail_link_audit_link_args_invalid_thread);
}

static void mail_link_audit_link_args_refuses_non_hex_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_expect(test,
        "{\"thread_id\":\"gggggggggggggggggggggggggggggggg\",\"person_id\":2,"
        "\"reason\":\"ok\",\"confirm\":\"x\"}", mail_link_audit_link_args_invalid_thread);
}

static void mail_link_audit_link_args_refuses_zero_thread_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_expect(test,
        "{\"thread_id\":\"00000000000000000000000000000000\",\"person_id\":2,"
        "\"reason\":\"ok\",\"confirm\":\"x\"}", mail_link_audit_link_args_invalid_thread);
}

static void mail_link_audit_link_args_refuses_missing_person_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    snprintf(mail_link_audit_link_args_json, sizeof mail_link_audit_link_args_json,
             "{\"thread_id\":\"%s\",\"reason\":\"ok\",\"confirm\":\"x\"}",
             mail_link_audit_link_args_hex);
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     mail_link_audit_link_args_invalid_person);
}

static void mail_link_audit_link_args_refuses_wrong_type_person_id(ctest_t *test) {
    static const char *const values[] = {"\"2\"", "true", "null", "[2]", "{}"};
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        mail_link_audit_link_args_build(values[index], "\"ok\"", "\"x\"");
        mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                         mail_link_audit_link_args_invalid_person);
    }
}

static void mail_link_audit_link_args_refuses_person_id_zero(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_build("0", "\"ok\"", "\"x\"");
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     mail_link_audit_link_args_invalid_person);
}

static void mail_link_audit_link_args_refuses_negative_person_id(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_build("-1", "\"ok\"", "\"x\"");
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     mail_link_audit_link_args_invalid_person);
}

static void mail_link_audit_link_args_refuses_non_integer_person_id(ctest_t *test) {
    static const char *const values[] = {"1.5", "1.0", "1e2"};
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        mail_link_audit_link_args_build(values[index], "\"ok\"", "\"x\"");
        mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                         mail_link_audit_link_args_invalid_person);
    }
}

static void mail_link_audit_link_args_refuses_person_id_above_uint32(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_build("4294967296", "\"ok\"", "\"x\"");
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     mail_link_audit_link_args_invalid_person);
}

static void mail_link_audit_link_args_refuses_person_id_above_int64(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_build("9223372036854775808", "\"ok\"", "\"x\"");
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     mail_link_audit_link_args_invalid_person);
}

static void mail_link_audit_link_args_refuses_missing_reason(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    snprintf(mail_link_audit_link_args_json, sizeof mail_link_audit_link_args_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"confirm\":\"x\"}",
             mail_link_audit_link_args_hex);
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     mail_link_audit_link_args_bad_reason);
}

static void mail_link_audit_link_args_refuses_wrong_type_reason(ctest_t *test) {
    static const char *const values[] = {"7", "true", "null", "[]", "{}"};
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        mail_link_audit_link_args_build("2", values[index], "\"x\"");
        mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                         mail_link_audit_link_args_bad_reason);
    }
}

static void mail_link_audit_link_args_refuses_empty_reason(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_build("2", "\"\"", "\"x\"");
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     mail_link_audit_link_args_bad_reason);
}

static void mail_link_audit_link_args_refuses_whitespace_only_reason(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    mail_link_audit_link_args_build("2", "\"   \"", "\"x\"");
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     mail_link_audit_link_args_bad_reason);
}

static void mail_link_audit_link_args_refuses_129_byte_reason(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char reason[160];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    reason[0] = '"';
    memset(reason + 1, 'a', 129U);
    reason[130] = '"';
    reason[131] = '\0';
    mail_link_audit_link_args_build("2", reason, "\"x\"");
    mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                     mail_link_audit_link_args_bad_reason);
}

static void mail_link_audit_link_args_refuses_ascii_control_reason(ctest_t *test) {
    static const char *const values[] = {"\"bad\\nline\"", "\"\\u0000\"", "\"\\u001f\"", "\"\\u007f\""};
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        mail_link_audit_link_args_build("2", values[index], "\"x\"");
        mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                         mail_link_audit_link_args_bad_reason);
    }
}

static void mail_link_audit_link_args_refuses_c1_control_reason(ctest_t *test) {
    static const char *const values[] = {"\"\\u0080\"", "\"\\u009f\""};
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        mail_link_audit_link_args_build("2", values[index], "\"x\"");
        mail_link_audit_link_args_expect(test, mail_link_audit_link_args_json,
                                         mail_link_audit_link_args_bad_reason);
    }
}

static void mail_link_audit_link_args_accepts_one_byte_reason(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_link_call_spec spec = {.caller = 1U, .person = 1U, .tool = 17U,
                                .args_json = mail_link_audit_link_args_json};
    call_reply fixed;
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    snprintf(mail_link_audit_link_args_json, sizeof mail_link_audit_link_args_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"x\","
             "\"confirm\":\"link thread %s to person 2\"}",
             mail_link_audit_link_args_hex, mail_link_audit_link_args_hex);
    CHECK(test, mail_link_bench_call(&mail_link_audit_link_args_bench, &spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_link_args_reply,
                                           sizeof mail_link_audit_link_args_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
}

static void mail_link_audit_link_args_accepts_128_byte_reason(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char reason[160];
    mail_link_call_spec spec = {.caller = 1U, .person = 1U, .tool = 17U,
                                .args_json = mail_link_audit_link_args_json};
    call_reply fixed;
    CHECK(test, mail_link_audit_link_args_seed(thread_id));
    memset(reason, 'a', 128U);
    reason[128] = '\0';
    snprintf(mail_link_audit_link_args_json, sizeof mail_link_audit_link_args_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"%s\","
             "\"confirm\":\"link thread %s to person 2\"}",
             mail_link_audit_link_args_hex, reason, mail_link_audit_link_args_hex);
    CHECK(test, mail_link_bench_call(&mail_link_audit_link_args_bench, &spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_link_args_reply,
                                           sizeof mail_link_audit_link_args_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
}

CTEST_SUITE("mail_link_audit_link_args",
            {"refuses_malformed_json", mail_link_audit_link_args_refuses_malformed_json},
            {"refuses_non_object_json", mail_link_audit_link_args_refuses_non_object_json},
            {"refuses_invalid_utf8_json", mail_link_audit_link_args_refuses_invalid_utf8_json},
            {"refuses_unknown_argument", mail_link_audit_link_args_refuses_unknown_argument},
            {"refuses_duplicate_arguments", mail_link_audit_link_args_refuses_duplicate_arguments},
            {"refuses_missing_thread_id", mail_link_audit_link_args_refuses_missing_thread_id},
            {"refuses_wrong_type_thread_id", mail_link_audit_link_args_refuses_wrong_type_thread_id},
            {"refuses_31_char_thread_id", mail_link_audit_link_args_refuses_31_char_thread_id},
            {"refuses_33_char_thread_id", mail_link_audit_link_args_refuses_33_char_thread_id},
            {"refuses_upper_case_thread_id", mail_link_audit_link_args_refuses_upper_case_thread_id},
            {"refuses_non_hex_thread_id", mail_link_audit_link_args_refuses_non_hex_thread_id},
            {"refuses_zero_thread_id", mail_link_audit_link_args_refuses_zero_thread_id},
            {"refuses_missing_person_id", mail_link_audit_link_args_refuses_missing_person_id},
            {"refuses_wrong_type_person_id", mail_link_audit_link_args_refuses_wrong_type_person_id},
            {"refuses_person_id_zero", mail_link_audit_link_args_refuses_person_id_zero},
            {"refuses_negative_person_id", mail_link_audit_link_args_refuses_negative_person_id},
            {"refuses_non_integer_person_id", mail_link_audit_link_args_refuses_non_integer_person_id},
            {"refuses_person_id_above_uint32", mail_link_audit_link_args_refuses_person_id_above_uint32},
            {"refuses_person_id_above_int64", mail_link_audit_link_args_refuses_person_id_above_int64},
            {"refuses_missing_reason", mail_link_audit_link_args_refuses_missing_reason},
            {"refuses_wrong_type_reason", mail_link_audit_link_args_refuses_wrong_type_reason},
            {"refuses_empty_reason", mail_link_audit_link_args_refuses_empty_reason},
            {"refuses_whitespace_only_reason", mail_link_audit_link_args_refuses_whitespace_only_reason},
            {"refuses_129_byte_reason", mail_link_audit_link_args_refuses_129_byte_reason},
            {"refuses_ascii_control_reason", mail_link_audit_link_args_refuses_ascii_control_reason},
            {"refuses_c1_control_reason", mail_link_audit_link_args_refuses_c1_control_reason},
            {"accepts_one_byte_reason", mail_link_audit_link_args_accepts_one_byte_reason},
            {"accepts_128_byte_reason", mail_link_audit_link_args_accepts_128_byte_reason})
