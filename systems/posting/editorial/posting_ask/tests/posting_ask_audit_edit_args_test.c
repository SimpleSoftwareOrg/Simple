#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "posting_ask_audit_kit.h"

static const char POSTING_ASK_AUDIT_EDIT_ID[] = "10000000000000000000000000000001";
static const char POSTING_ASK_AUDIT_EDIT_MISSING_ID[] = "10000000000000000000000000000063";
static const char POSTING_ASK_AUDIT_EDIT_HASH[] =
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";

static void posting_ask_audit_edit_setup(ctest_t *test) {
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    posting_ask_audit_snapshot();
}

static void posting_ask_audit_edit_seed(ctest_t *test, uint32_t num, const char *text,
                                        uint8_t hash[EDITORIAL_HASH_BYTES]) {
    posting_ask_bench_post_spec spec = {.num = num, .channel = 1u,
                                        .start_utc = POSTING_ASK_BENCH_START_UTC + 100, .text = text};
    CHECK(test, posting_ask_bench_seed_post(&spec, hash));
}

static void posting_ask_audit_edit_expect_table(ctest_t *test, const char *const *args, uint32_t count,
                                                uint8_t reason) {
    uint8_t outcome = reason == POSTING_REASON_BAD_ARGS ? POSTING_OUTCOME_INVALID : POSTING_OUTCOME_REFUSED;
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = "{}"};
    for (uint32_t idx = 0u; idx < count; idx++) {
        call.args = args[idx];
        posting_ask_audit_refused(test, &call, outcome, reason);
    }
}

static void t_posting_ask_audit_edit_missing_post_id_refused(ctest_t *test) {
    static const char *const cases[] = {"{}", "{\"text_blob\":{\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"bytes\":0}}"};
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_edit_expect_table(test, cases, sizeof cases / sizeof cases[0], POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_edit_neither_text_nor_blob_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"post_id\":\"10000000000000000000000000000001\"}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"images\":[\"a\"]}"
    };
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_edit_expect_table(test, cases, sizeof cases / sizeof cases[0], POSTING_REASON_INLINE_TEXT);
}

static void t_posting_ask_audit_edit_text_without_post_or_not_string_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"text\":\"inline\"}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"text\":null}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"text\":7}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"text\":[]}"
    };
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_edit_expect_table(test, cases, sizeof cases / sizeof cases[0], POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_edit_inline_text_missing_post_not_found(ctest_t *test) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000001\",\"text\":\"inline\"}"};
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
}

static void t_posting_ask_audit_edit_post_id_wrong_type(ctest_t *test) {
    static const char *const cases[] = {"{\"post_id\":7}", "{\"post_id\":true}", "{\"post_id\":null}",
                                        "{\"post_id\":[]}", "{\"post_id\":{}}"};
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_edit_expect_table(test, cases, sizeof cases / sizeof cases[0], POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_edit_post_id_hex_refused(ctest_t *test) {
    char args[256];
    char identifier[40];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_id_hex(0x10u, 1u, identifier);
    identifier[31] = '\0';
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", identifier);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    posting_ask_audit_id_hex(0x10u, 1u, identifier);
    memcpy(identifier + 32, "0", 2u);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", identifier);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", "1000000000000000000000000000000A");
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", "1000000000000000000000000000000g");
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", "00000000000000000000000000000000");
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_edit_text_blob_wrong_type(ctest_t *test) {
    static const char *const cases[] = {
        "{\"post_id\":\"10000000000000000000000000000001\",\"text_blob\":7}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"text_blob\":true}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"text_blob\":null}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"text_blob\":[]}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"text_blob\":\"x\"}"
    };
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_edit_expect_table(test, cases, sizeof cases / sizeof cases[0], POSTING_REASON_BAD_BLOB);
}

static void t_posting_ask_audit_edit_blob_hash_refused(ctest_t *test) {
    static const char *const bad_hash[] = {
        "", "0000000000000000000000000000000000000000000000000000000000000000",
        "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaag"
    };
    char args[256];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    for (uint32_t idx = 0u; idx < sizeof bad_hash / sizeof bad_hash[0]; idx++) {
        (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":0}}",
                       POSTING_ASK_AUDIT_EDIT_ID, bad_hash[idx]);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_BLOB);
    }
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":7,\"bytes\":0}}",
                   POSTING_ASK_AUDIT_EDIT_ID);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_BLOB);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text_blob\":{\"bytes\":0}}",
                   POSTING_ASK_AUDIT_EDIT_ID);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_BLOB);
}

static void t_posting_ask_audit_edit_blob_bytes_refused(ctest_t *test) {
    static const char *const bad_values[] = {"\"0\"", "true", "null", "[]", "{}", "-1", "1.5", "1e2"};
    char args[256];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    for (uint32_t idx = 0u; idx < sizeof bad_values / sizeof bad_values[0]; idx++) {
        (void)snprintf(args, sizeof args,
                       "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":%s}}",
                       POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH, bad_values[idx]);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_BLOB);
    }
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\"}}",
                   POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_BLOB);
}

static void t_posting_ask_audit_edit_blob_bytes_too_long(ctest_t *test) {
    static const char *const values[] = {"8193", "65535", "65536"};
    char args[256];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    for (uint32_t idx = 0u; idx < sizeof values / sizeof values[0]; idx++) {
        (void)snprintf(args, sizeof args,
                       "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":%s}}",
                       POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH, values[idx]);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_TOO_LONG);
    }
}

static void t_posting_ask_audit_edit_blob_keys_refused(ctest_t *test) {
    char args[256];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    (void)snprintf(args, sizeof args,
                   "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":0,\"extra\":1}}",
                   POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_BLOB);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":0},\"extra\":1}",
                   POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args,
                   "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"hash\":\"%s\",\"bytes\":0}}",
                   POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH, POSTING_ASK_AUDIT_EDIT_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args,
                   "{\"post_id\":\"%s\",\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":0}}",
                   POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args,
                   "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":0,\"bytes\":1}}",
                   POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args,
                   "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":0},\"images\":[\"a\"],\"images\":[\"b\"]}",
                   POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_edit_images_wrong_type(ctest_t *test) {
    static const char *const values[] = {"\"x\"", "7", "true", "null", "{}"};
    char args[256];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    for (uint32_t idx = 0u; idx < sizeof values / sizeof values[0]; idx++) {
        (void)snprintf(args, sizeof args,
                       "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":0},\"images\":%s}",
                       POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH, values[idx]);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    }
}

static void t_posting_ask_audit_edit_images_rules_refused(ctest_t *test) {
    static const char *const lists[] = {
        "[\"a\",\"b\",\"c\",\"d\",\"e\"]", "[7]", "[true]", "[null]", "[[]]", "[{}]", "[\"\"]",
        "[\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"]", "[\"Abc\"]", "[\"a_b\"]", "[\"a b\"]"
    };
    static const uint8_t reasons[] = {4u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u};
    char args[256];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    for (uint32_t idx = 0u; idx < sizeof lists / sizeof lists[0]; idx++) {
        (void)snprintf(args, sizeof args,
                       "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":0},\"images\":%s}",
                       POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH, lists[idx]);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, reasons[idx]);
    }
}

static void t_posting_ask_audit_edit_images_bounds_accepted(ctest_t *test) {
    static const char *const lists[] = {"[]", "[\"a\"]", "[\"a\",\"b-c\",\"d0\",\"z\"]",
                                        "[\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"]"};
    char args[256];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    for (uint32_t idx = 0u; idx < sizeof lists / sizeof lists[0]; idx++) {
        (void)snprintf(args, sizeof args,
                       "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":0},\"images\":%s}",
                       POSTING_ASK_AUDIT_EDIT_MISSING_ID, POSTING_ASK_AUDIT_EDIT_HASH, lists[idx]);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
    }
}

static void t_posting_ask_audit_edit_blob_unknown_refused(ctest_t *test) {
    char args[256];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_edit_seed(test, 1u, "Original text", hash);
    posting_ask_audit_snapshot();
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":5}}",
                   POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BLOB_MISSING);
}

static void t_posting_ask_audit_edit_blob_size_mismatch(ctest_t *test) {
    char args[256];
    char hash_hex[65];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    const char *body = "seventeen bytes!!";
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_edit_seed(test, 1u, "Original text", hash);
    posting_ask_audit_put_blob(body, 17u, hash);
    posting_ask_audit_hash_hex(hash, hash_hex);
    posting_ask_audit_snapshot();
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":16}}",
                   POSTING_ASK_AUDIT_EDIT_ID, hash_hex);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BLOB_MISSING);
}

static void t_posting_ask_audit_edit_blob_hash_mismatch(ctest_t *test) {
    char args[256];
    char hash_hex[65];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    const char *body = "seventeen bytes!!";
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_edit_seed(test, 1u, "Original text", hash);
    posting_ask_audit_put_blob(body, 17u, hash);
    posting_ask_audit_hash_hex(hash, hash_hex);
    posting_ask_audit_corrupt_blob(0u, 'X');
    posting_ask_audit_snapshot();
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":17}}",
                   POSTING_ASK_AUDIT_EDIT_ID, hash_hex);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BLOB_MISMATCH);
}

static void t_posting_ask_audit_edit_blob_empty_hash_mismatch(ctest_t *test) {
    char args[256];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_edit_seed(test, 1u, "Original text", hash);
    posting_ask_audit_snapshot();
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":0}}",
                   POSTING_ASK_AUDIT_EDIT_ID, POSTING_ASK_AUDIT_EDIT_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_BLOB_MISMATCH);
}

static void t_posting_ask_audit_edit_blob_bounds_accepted(ctest_t *test) {
    static unsigned char body[EDITORIAL_TEXT_MAX];
    char args[256];
    char hash_hex[65];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    memset(body, 'b', sizeof body);
    posting_ask_audit_edit_setup(test);
    posting_ask_audit_edit_seed(test, 1u, "Original text", hash);
    posting_ask_audit_put_blob(NULL, 0u, hash);
    posting_ask_audit_hash_hex(hash, hash_hex);
    posting_ask_audit_snapshot();
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":0}}",
                   POSTING_ASK_AUDIT_EDIT_ID, hash_hex);
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 0u);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_EDIT_WANTED), 1u);
    posting_ask_audit_put_blob(body, EDITORIAL_TEXT_MAX, hash);
    posting_ask_audit_hash_hex(hash, hash_hex);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":8192}}",
                   POSTING_ASK_AUDIT_EDIT_ID, hash_hex);
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 8192u);
}

CTEST_SUITE("posting_ask_audit_edit_args",
            {"edit_missing_post_id_refused", t_posting_ask_audit_edit_missing_post_id_refused},
            {"edit_neither_text_nor_blob_refused", t_posting_ask_audit_edit_neither_text_nor_blob_refused},
            {"edit_text_without_post_or_not_string_refused", t_posting_ask_audit_edit_text_without_post_or_not_string_refused},
            {"edit_inline_text_missing_post_not_found", t_posting_ask_audit_edit_inline_text_missing_post_not_found},
            {"edit_post_id_wrong_type", t_posting_ask_audit_edit_post_id_wrong_type},
            {"edit_post_id_hex_refused", t_posting_ask_audit_edit_post_id_hex_refused},
            {"edit_text_blob_wrong_type", t_posting_ask_audit_edit_text_blob_wrong_type},
            {"edit_blob_hash_refused", t_posting_ask_audit_edit_blob_hash_refused},
            {"edit_blob_bytes_refused", t_posting_ask_audit_edit_blob_bytes_refused},
            {"edit_blob_bytes_too_long", t_posting_ask_audit_edit_blob_bytes_too_long},
            {"edit_blob_keys_refused", t_posting_ask_audit_edit_blob_keys_refused},
            {"edit_images_wrong_type", t_posting_ask_audit_edit_images_wrong_type},
            {"edit_images_rules_refused", t_posting_ask_audit_edit_images_rules_refused},
            {"edit_images_bounds_accepted", t_posting_ask_audit_edit_images_bounds_accepted},
            {"edit_blob_unknown_refused", t_posting_ask_audit_edit_blob_unknown_refused},
            {"edit_blob_size_mismatch", t_posting_ask_audit_edit_blob_size_mismatch},
            {"edit_blob_hash_mismatch", t_posting_ask_audit_edit_blob_hash_mismatch},
            {"edit_blob_empty_hash_mismatch", t_posting_ask_audit_edit_blob_empty_hash_mismatch},
            {"edit_blob_bounds_accepted", t_posting_ask_audit_edit_blob_bounds_accepted})
