#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify_answer/verify_answer.h"

verify_answer_result verify_answer_audit_make_result(uint8_t answer_code, uint16_t point_x,
                                                     uint16_t point_y, uint8_t step_id);
void verify_answer_audit_expect_accept_default(ctest_t *test, uint8_t question_id,
                                               const char *reply,
                                               const verify_answer_result *expected);
void verify_answer_audit_expect_accept_core_default(ctest_t *test, uint8_t question_id,
                                                    core_str_t reply,
                                                    const verify_answer_result *expected);
void verify_answer_audit_expect_reject_default(ctest_t *test, uint8_t question_id, const char *reply);
void verify_answer_audit_expect_reject_core_default(ctest_t *test, uint8_t question_id,
                                                    core_str_t reply);
void verify_answer_audit_expect_reject_table(ctest_t *test, uint8_t question_id,
                                             const char *const *replies, size_t count);

static void t_verify_answer_audit_reply_of_256_bytes_is_accepted(ctest_t *test) {
    static char reply[256];
    static char snapshot[256];
    core_str_t text = {.ptr = reply, .len = sizeof reply};
    verify_answer_result expected = verify_answer_audit_make_result(1u, 0u, 0u, 0u);
    memcpy(reply, "{\"answer\":\"yes\"}", 16u);
    memset(reply + 16, ' ', 240u);
    memcpy(snapshot, reply, sizeof reply);
    verify_answer_audit_expect_accept_core_default(test, 1u, text, &expected);
    CHECK_EQ_MEM(test, reply, sizeof reply, snapshot, sizeof snapshot);
}

static void t_verify_answer_audit_reply_of_257_bytes_is_refused(ctest_t *test) {
    static char reply[257];
    static char snapshot[257];
    core_str_t text = {.ptr = reply, .len = sizeof reply};
    memcpy(reply, "{\"answer\":\"yes\"}", 16u);
    memset(reply + 16, ' ', 241u);
    memcpy(snapshot, reply, sizeof reply);
    verify_answer_audit_expect_reject_core_default(test, 1u, text);
    CHECK_EQ_MEM(test, reply, sizeof reply, snapshot, sizeof snapshot);
}

static void t_verify_answer_audit_reply_allows_json_whitespace(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"yes\"}",
        " {\"answer\":\"yes\"}",
        "\t{\"answer\":\"yes\"}",
        "\n{\"answer\":\"yes\"}",
        "\r{\"answer\":\"yes\"}",
        "{\"answer\":\"yes\"} ",
        "{\"answer\":\"yes\"}\t",
        "{\"answer\":\"yes\"}\n",
        "{\"answer\":\"yes\"}\r",
        " \t\r\n{\"answer\":\"yes\"} \t\r\n"
    };
    verify_answer_result expected = verify_answer_audit_make_result(1u, 0u, 0u, 0u);
    for (size_t index = 0u; index < sizeof replies / sizeof replies[0]; index++) {
        verify_answer_audit_expect_accept_default(test, 1u, replies[index], &expected);
    }
}

static void t_verify_answer_audit_reply_allows_whitespace_between_tokens(ctest_t *test) {
    verify_answer_result expected = verify_answer_audit_make_result(1u, 0u, 0u, 0u);
    verify_answer_audit_expect_accept_default(test, 1u,
        "{ \"answer\" : \"yes\" }", &expected);
}

static void t_verify_answer_audit_reply_refuses_non_json_whitespace(ctest_t *test) {
    static const char *const replies[] = {
        "\f{\"answer\":\"yes\"}",
        "\v{\"answer\":\"yes\"}",
        "{\"answer\":\"yes\"}\f",
        "{\"answer\":\"yes\"}\v"
    };
    verify_answer_audit_expect_reject_table(test, 1u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_reply_refuses_any_other_trailing_byte(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"yes\"}x",
        "{\"answer\":\"yes\"},",
        "{\"answer\":\"yes\"}1",
        "{\"answer\":\"yes\"}}",
        "{\"answer\":\"yes\"}]",
        "{\"answer\":\"yes\"}:"
    };
    char reply[17];
    core_str_t text;
    verify_answer_audit_expect_reject_table(test, 1u, replies,
                                            sizeof replies / sizeof replies[0]);
    memcpy(reply, "{\"answer\":\"yes\"}", 16u);
    reply[16] = '\0';
    text.ptr = reply;
    text.len = sizeof reply;
    verify_answer_audit_expect_reject_core_default(test, 1u, text);
}

static void t_verify_answer_audit_reply_refuses_second_object(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"yes\"}{\"answer\":\"no\"}",
        "{\"answer\":\"yes\"} {\"answer\":\"no\"}",
        "{\"answer\":\"yes\"}\t{\"answer\":\"no\"}"
    };
    verify_answer_audit_expect_reject_table(test, 1u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_reply_refuses_non_object_root(ctest_t *test) {
    static const char *const replies[] = {
        "[]",
        "[{\"answer\":\"yes\"}]",
        "\"yes\"",
        "7",
        "true",
        "false",
        "null",
        " \t\r\n"
    };
    verify_answer_audit_expect_reject_table(test, 1u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_reply_refuses_empty_reply(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 1u, "");
}

static void t_verify_answer_audit_reply_refuses_null_pointer(ctest_t *test) {
    verify_answer_audit_expect_reject_core_default(test, 1u, (core_str_t){NULL, 0u});
    verify_answer_audit_expect_reject_core_default(test, 1u, (core_str_t){NULL, 5u});
}

static void t_verify_answer_audit_reply_refuses_malformed_json(ctest_t *test) {
    static const char *const replies[] = {
        "{",
        "{\"answer\"}",
        "{\"answer\":}",
        "{\"answer\":\"yes\",}",
        "{\"answer\":\"yes\" \"extra\":1}",
        "{\"answer\":\"yes\"",
        "{\"answer\":\"y\\q\"}",
        "{\"answer\":\"\\u12\"}"
    };
    verify_answer_audit_expect_reject_table(test, 1u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_reply_refuses_string_over_16_bytes(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"yes\",\"abcdefghijklmnopq\":1}",
        "{\"answer\":\"abcdefghijklmnopq\"}"
    };
    verify_answer_audit_expect_reject_table(test, 1u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_reply_refuses_escaped_unknown_key(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 1u,
        "{\"answer\":\"yes\",\"\\u0078\":1}");
}

static void t_verify_answer_audit_reply_refuses_null_result_pointer(ctest_t *test) {
    CHECK(test, !verify_answer_parse(1u, NULL, core_str_from_cstr("{\"answer\":\"yes\"}"), NULL));
}

static void t_verify_answer_audit_unknown_question_id_is_refused(ctest_t *test) {
    static const uint8_t question_ids[] = {0u, 9u, 12u, 255u};
    for (size_t index = 0u; index < sizeof question_ids / sizeof question_ids[0]; index++) {
        verify_answer_audit_expect_reject_default(test, question_ids[index],
            "{\"answer\":\"yes\"}");
    }
}

CTEST_SUITE("verify_answer_audit_reply",
    {"reply_of_256_bytes_is_accepted", t_verify_answer_audit_reply_of_256_bytes_is_accepted},
    {"reply_of_257_bytes_is_refused", t_verify_answer_audit_reply_of_257_bytes_is_refused},
    {"reply_allows_json_whitespace", t_verify_answer_audit_reply_allows_json_whitespace},
    {"reply_allows_whitespace_between_tokens", t_verify_answer_audit_reply_allows_whitespace_between_tokens},
    {"reply_refuses_non_json_whitespace", t_verify_answer_audit_reply_refuses_non_json_whitespace},
    {"reply_refuses_any_other_trailing_byte", t_verify_answer_audit_reply_refuses_any_other_trailing_byte},
    {"reply_refuses_second_object", t_verify_answer_audit_reply_refuses_second_object},
    {"reply_refuses_non_object_root", t_verify_answer_audit_reply_refuses_non_object_root},
    {"reply_refuses_empty_reply", t_verify_answer_audit_reply_refuses_empty_reply},
    {"reply_refuses_null_pointer", t_verify_answer_audit_reply_refuses_null_pointer},
    {"reply_refuses_malformed_json", t_verify_answer_audit_reply_refuses_malformed_json},
    {"reply_refuses_string_over_16_bytes", t_verify_answer_audit_reply_refuses_string_over_16_bytes},
    {"reply_refuses_escaped_unknown_key", t_verify_answer_audit_reply_refuses_escaped_unknown_key},
    {"reply_refuses_null_result_pointer", t_verify_answer_audit_reply_refuses_null_result_pointer},
    {"unknown_question_id_is_refused", t_verify_answer_audit_unknown_question_id_is_refused})
