#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/content_bind/content_bind.h"

static unsigned char content_bind_audit_reply_work[CBIND_REPLY_WORK_BYTES];

static void content_bind_audit_reply_reject(ctest_t *test, const char *body) {
    static const char sentinel[] = "sentinel";
    static cbind_reply_parsed parsed;
    parsed = (cbind_reply_parsed){.text = {sentinel, 8u}, .is_error = 1u};
    CHECK(test, !cbind_parse_reply(core_str_from_cstr(body), content_bind_audit_reply_work,
                                   sizeof content_bind_audit_reply_work, &parsed));
    CHECK_EQ_U64(test, parsed.text.len, 0u);
}

static void content_bind_audit_reply_accept(ctest_t *test, const char *body) {
    static cbind_reply_parsed parsed;
    parsed = (cbind_reply_parsed){0};
    CHECK(test, cbind_parse_reply(core_str_from_cstr(body), content_bind_audit_reply_work,
                                  sizeof content_bind_audit_reply_work, &parsed));
    CHECK_EQ_U64(test, parsed.is_error, 0u);
}

static void t_content_bind_audit_reply_duplicate_recognized_keys(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"id\":2,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]},"
        "\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"error\":{},\"error\":{}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],"
        "\"content\":[{\"type\":\"text\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],"
        "\"isError\":false,\"isError\":false}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"type\":\"text\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\",\"text\":\"y\"}]}}"
    };
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        content_bind_audit_reply_reject(test, bodies[index]);
    }
}

static void t_content_bind_audit_reply_malformed_json(ctest_t *test) {
    static const char *const bodies[] = {"", "{", "{\"jsonrpc\":\"2.0\",}", "{\"jsonrpc\":\"2.0\\q\"}"};
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        content_bind_audit_reply_reject(test, bodies[index]);
    }
}

static void t_content_bind_audit_reply_bad_escape(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"bad\\q\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"bad\\u12\"}]}}"
    };
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        content_bind_audit_reply_reject(test, bodies[index]);
    }
}

static void t_content_bind_audit_reply_invalid_surrogate_pairs(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"\\ud83d\\u0041\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"\\ud83d\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"\\ude00\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"\\ude00\\ud83d\"}]}}"
    };
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        content_bind_audit_reply_reject(test, bodies[index]);
    }
}

static void t_content_bind_audit_reply_result_with_error(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]},"
        "\"error\":{\"code\":-32000}}",
        "{\"jsonrpc\":\"2.0\",\"error\":{\"code\":-32000},"
        "\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]}}"
    };
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        content_bind_audit_reply_reject(test, bodies[index]);
    }
}

static void t_content_bind_audit_reply_error_object(ctest_t *test) {
    content_bind_audit_reply_reject(test,
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"error\":{\"code\":-32000,\"message\":\"no\"}}");
}

static void t_content_bind_audit_reply_non_object_result(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"result\":7}",
        "{\"jsonrpc\":\"2.0\",\"result\":[]}",
        "{\"jsonrpc\":\"2.0\",\"result\":\"x\"}",
        "{\"jsonrpc\":\"2.0\",\"result\":null}"
    };
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        content_bind_audit_reply_reject(test, bodies[index]);
    }
}

static void t_content_bind_audit_reply_missing_fields(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\"}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"isError\":false}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\"}]}}"
    };
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        content_bind_audit_reply_reject(test, bodies[index]);
    }
}

static void t_content_bind_audit_reply_empty_content(ctest_t *test) {
    content_bind_audit_reply_reject(test, "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[]}}");
}

static void t_content_bind_audit_reply_non_text_first_item(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"image\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"textx\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[7]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[[]]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":null}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":{}}}"
    };
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        content_bind_audit_reply_reject(test, bodies[index]);
    }
}

static void t_content_bind_audit_reply_non_string_text(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":7}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":null}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":true}]}}"
    };
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        content_bind_audit_reply_reject(test, bodies[index]);
    }
}

static void t_content_bind_audit_reply_non_boolean_is_error(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],\"isError\":\"no\"}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],\"isError\":0}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],\"isError\":null}}"
    };
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        content_bind_audit_reply_reject(test, bodies[index]);
    }
}

static void t_content_bind_audit_reply_top_level_not_object(ctest_t *test) {
    static const char *const bodies[] = {"[]", "\"x\"", "7", "null", "true"};
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        content_bind_audit_reply_reject(test, bodies[index]);
    }
}

static void t_content_bind_audit_reply_trailing_token(ctest_t *test) {
    content_bind_audit_reply_reject(test,
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]}} trailing");
}

static void t_content_bind_audit_reply_id_object_and_array_refused(ctest_t *test) {
    content_bind_audit_reply_reject(test,
        "{\"jsonrpc\":\"2.0\",\"id\":{},\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]}}");
    content_bind_audit_reply_reject(test,
        "{\"jsonrpc\":\"2.0\",\"id\":[],\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]}}");
}

static void t_content_bind_audit_reply_later_content_items_ignored(ctest_t *test) {
    content_bind_audit_reply_accept(test,
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"},"
        "{\"type\":\"image\",\"text\":7},7]}}");
}

static void t_content_bind_audit_reply_decode_string_refusals(ctest_t *test) {
    static unsigned char room[CBIND_REPLY_WORK_BYTES];
    static core_str_t decoded;
    CHECK(test, !cbind_decode_json_string(core_str_from_cstr("\"x\""), room, sizeof room, NULL));
    CHECK(test, !cbind_decode_json_string(core_str_from_cstr("\"x\""), NULL, sizeof room, &decoded));
    CHECK(test, !cbind_decode_json_string(core_str_from_cstr("\"x\""), room, 1u, &decoded));
    CHECK(test, !cbind_decode_json_string(core_str_from_cstr("\"x\""), room, (size_t)WORK_CONTENT_BLOB_BYTES_MAX * 2u + 2u, &decoded));
    CHECK(test, !cbind_decode_json_string((core_str_t){NULL, 0u}, room, sizeof room, &decoded));
    CHECK(test, !cbind_decode_json_string((core_str_t){"\"x\"", CBIND_REPLY_BODY_MAX + 1u}, room, sizeof room, &decoded));
    CHECK(test, !cbind_decode_json_string(core_str_from_cstr("7"), room, sizeof room, &decoded));
    CHECK(test, !cbind_decode_json_string(core_str_from_cstr("\"x\" y"), room, sizeof room, &decoded));
    CHECK(test, !cbind_decode_json_string(core_str_from_cstr("\"bad\\q\""), room, sizeof room, &decoded));
}

static void t_content_bind_audit_reply_decode_small_work_bytes_refused(ctest_t *test) {
    static unsigned char room[CBIND_REPLY_WORK_BYTES];
    static core_str_t decoded;
    memset(room, 0, sizeof room);
    CHECK(test, !cbind_decode_json_string(core_str_from_cstr("\"x\""), room, 4096u, &decoded));
    CHECK_EQ_U64(test, decoded.len, 0u);
}

static void t_content_bind_audit_reply_refusal_codes(ctest_t *test) {
    CHECK_EQ_U64(test, cbind_refusal_fail_code(core_str_from_cstr("not_found")), WORK_FAIL_BLOB_MISSING);
    CHECK_EQ_U64(test, cbind_refusal_fail_code(core_str_from_cstr("lease_lost")), WORK_FAIL_LEASE_LOST);
    CHECK_EQ_U64(test, cbind_refusal_fail_code(core_str_from_cstr("bad_content")), WORK_FAIL_BAD_CONTENT);
    CHECK_EQ_U64(test, cbind_refusal_fail_code(core_str_from_cstr("unknown")), WORK_FAIL_BLOB_FETCH);
    CHECK_EQ_U64(test, cbind_refusal_fail_code(core_str_from_cstr("")), WORK_FAIL_BLOB_FETCH);
    CHECK_EQ_U64(test, cbind_refusal_fail_code((core_str_t){NULL, 5u}), WORK_FAIL_BLOB_FETCH);
}

CTEST_SUITE("content_bind_audit_reply",
    {"content_bind_audit_reply_duplicate_recognized_keys", t_content_bind_audit_reply_duplicate_recognized_keys},
    {"content_bind_audit_reply_malformed_json", t_content_bind_audit_reply_malformed_json},
    {"content_bind_audit_reply_bad_escape", t_content_bind_audit_reply_bad_escape},
    {"content_bind_audit_reply_invalid_surrogate_pairs", t_content_bind_audit_reply_invalid_surrogate_pairs},
    {"content_bind_audit_reply_result_with_error", t_content_bind_audit_reply_result_with_error},
    {"content_bind_audit_reply_error_object", t_content_bind_audit_reply_error_object},
    {"content_bind_audit_reply_non_object_result", t_content_bind_audit_reply_non_object_result},
    {"content_bind_audit_reply_missing_fields", t_content_bind_audit_reply_missing_fields},
    {"content_bind_audit_reply_empty_content", t_content_bind_audit_reply_empty_content},
    {"content_bind_audit_reply_non_text_first_item", t_content_bind_audit_reply_non_text_first_item},
    {"content_bind_audit_reply_non_string_text", t_content_bind_audit_reply_non_string_text},
    {"content_bind_audit_reply_non_boolean_is_error", t_content_bind_audit_reply_non_boolean_is_error},
    {"content_bind_audit_reply_top_level_not_object", t_content_bind_audit_reply_top_level_not_object},
    {"content_bind_audit_reply_trailing_token", t_content_bind_audit_reply_trailing_token},
    {"content_bind_audit_reply_id_object_and_array_refused", t_content_bind_audit_reply_id_object_and_array_refused},
    {"content_bind_audit_reply_later_content_items_ignored", t_content_bind_audit_reply_later_content_items_ignored},
    {"content_bind_audit_reply_decode_string_refusals", t_content_bind_audit_reply_decode_string_refusals},
    {"content_bind_audit_reply_refusal_codes", t_content_bind_audit_reply_refusal_codes},
    {"content_bind_audit_reply_decode_small_work_bytes_refused", t_content_bind_audit_reply_decode_small_work_bytes_refused}
)
