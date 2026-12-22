#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/work/content_bind/content_bind.h"

void content_bind_audit_run_envelope(ctest_t *test, const char *envelope, uint8_t expected_code);
void content_bind_audit_open_text(ctest_t *test, const char *job_text, uint32_t job_len);
void content_bind_audit_reply_envelope(const void *envelope, size_t envelope_len);
void content_bind_audit_expect_fail(ctest_t *test, uint8_t expected_code, uint8_t expected_slot);

static void content_bind_audit_answer_run_table(ctest_t *test, const char *const *envelopes, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        content_bind_audit_run_envelope(test, envelopes[index], WORK_FAIL_BLOB_FETCH);
    }
}

static void t_content_bind_audit_answer_duplicate_recognized_key(ctest_t *test) {
    content_bind_audit_run_envelope(test,
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\",\"text\":\"y\"}]}}",
        WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_answer_malformed_json(ctest_t *test) {
    content_bind_audit_run_envelope(test, "{\"jsonrpc\":\"2.0\"", WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_answer_bad_escape(ctest_t *test) {
    content_bind_audit_run_envelope(test,
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"bad\\q\"}]}}",
        WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_answer_invalid_surrogate_pair(ctest_t *test) {
    content_bind_audit_run_envelope(test,
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"\\ud83d\\u0041\"}]}}",
        WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_answer_result_with_error(ctest_t *test) {
    content_bind_audit_run_envelope(test,
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]},"
        "\"error\":{\"code\":-32000}}",
        WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_answer_rpc_error_object(ctest_t *test) {
    content_bind_audit_run_envelope(test,
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"error\":{\"code\":-32000,\"message\":\"no\"}}",
        WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_answer_non_object_result(ctest_t *test) {
    static const char *const envelopes[] = {
        "{\"jsonrpc\":\"2.0\",\"result\":7}",
        "{\"jsonrpc\":\"2.0\",\"result\":[]}",
        "{\"jsonrpc\":\"2.0\",\"result\":\"x\"}",
        "{\"jsonrpc\":\"2.0\",\"result\":null}"
    };
    content_bind_audit_answer_run_table(test, envelopes, sizeof envelopes / sizeof envelopes[0]);
}

static void t_content_bind_audit_answer_missing_content(ctest_t *test) {
    content_bind_audit_run_envelope(test, "{\"jsonrpc\":\"2.0\",\"result\":{}}", WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_answer_empty_content(ctest_t *test) {
    content_bind_audit_run_envelope(test, "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[]}}", WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_answer_non_text_first_item(ctest_t *test) {
    static const char *const envelopes[] = {
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"image\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"textx\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[7]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[[]]}}"
    };
    content_bind_audit_answer_run_table(test, envelopes, sizeof envelopes / sizeof envelopes[0]);
}

static void t_content_bind_audit_answer_non_string_text(ctest_t *test) {
    content_bind_audit_run_envelope(test,
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":7}]}}",
        WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_answer_non_boolean_is_error(ctest_t *test) {
    static const char *const envelopes[] = {
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],\"isError\":\"no\"}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],\"isError\":0}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],\"isError\":null}}"
    };
    content_bind_audit_answer_run_table(test, envelopes, sizeof envelopes / sizeof envelopes[0]);
}

static void t_content_bind_audit_answer_empty_body(ctest_t *test) {
    content_bind_audit_run_envelope(test, "", WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_answer_oversized_body(ctest_t *test) {
    static unsigned char padded[CBIND_REPLY_BODY_MAX + 1];
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    memset(padded, ' ', sizeof padded);
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_reply_envelope(padded, sizeof padded);
    content_bind_audit_expect_fail(test, WORK_FAIL_BLOB_TOO_LARGE, 0u);
}

CTEST_SUITE("content_bind_audit_answer",
    {"content_bind_audit_answer_duplicate_recognized_key", t_content_bind_audit_answer_duplicate_recognized_key},
    {"content_bind_audit_answer_malformed_json", t_content_bind_audit_answer_malformed_json},
    {"content_bind_audit_answer_bad_escape", t_content_bind_audit_answer_bad_escape},
    {"content_bind_audit_answer_invalid_surrogate_pair", t_content_bind_audit_answer_invalid_surrogate_pair},
    {"content_bind_audit_answer_result_with_error", t_content_bind_audit_answer_result_with_error},
    {"content_bind_audit_answer_rpc_error_object", t_content_bind_audit_answer_rpc_error_object},
    {"content_bind_audit_answer_non_object_result", t_content_bind_audit_answer_non_object_result},
    {"content_bind_audit_answer_missing_content", t_content_bind_audit_answer_missing_content},
    {"content_bind_audit_answer_empty_content", t_content_bind_audit_answer_empty_content},
    {"content_bind_audit_answer_non_text_first_item", t_content_bind_audit_answer_non_text_first_item},
    {"content_bind_audit_answer_non_string_text", t_content_bind_audit_answer_non_string_text},
    {"content_bind_audit_answer_non_boolean_is_error", t_content_bind_audit_answer_non_boolean_is_error},
    {"content_bind_audit_answer_empty_body", t_content_bind_audit_answer_empty_body},
    {"content_bind_audit_answer_oversized_body", t_content_bind_audit_answer_oversized_body}
)
