#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/fmt/a2uiwire/session_client_fixture.h"

static a2ui_scratch_t scratch;
static a2ui_in_event_t event;
static char long_line[A2UI_MAX_INBOUND_LINE + 64];
static char expected_fill[256];

static void check_span_eq(ctest_t *test, core_str_t line, a2ui_span_t span, const char *expected) {
    size_t exp_len = strlen(expected);
    CHECK(test, span.offset + span.len <= line.len);
    CHECK_EQ_MEM(test, line.ptr + span.offset, span.len, expected, exp_len);
}

static size_t build_padded_action(char *dst, size_t content_len, bool with_newline) {
    static const char head[] =
        "{\"version\":\"1.0\",\"action\":{\"name\":\"a\",\"surfaceId\":\"s\","
        "\"sourceComponentId\":\"c\",\"timestamp\":\"t\",\"context\":{\"p\":\"";
    static const char tail[] = "\"}}}";
    size_t head_len = sizeof head - 1u;
    size_t tail_len = sizeof tail - 1u;
    size_t pad_len = content_len - head_len - tail_len;
    memcpy(dst, head, head_len);
    memset(dst + head_len, 'x', pad_len);
    memcpy(dst + head_len + pad_len, tail, tail_len);
    if (with_newline) {
        dst[content_len] = '\n';
        return content_len + 1u;
    }
    return content_len;
}

static void test_client_fixture_decodes_as_action(ctest_t *test) {
    const char *raw = (const char *)session_client_fixture;
    size_t total = session_client_fixture_len;
    size_t start = 0;
    size_t count = 0;
    while (start < total) {
        size_t end = start;
        while (end < total && raw[end] != '\n') {
            end++;
        }
        size_t span = end < total ? (end - start + 1u) : (end - start);
        core_str_t line = {raw + start, span};
        CHECK(test, a2ui_decode_line(&scratch, line, &event));
        CHECK_EQ_I64(test, event.kind, A2UI_IN_ACTION);
        CHECK_EQ_I64(test, event.reason, A2UI_REASON_NONE);
        CHECK_EQ_STR(test, event.action.version, "1.0");
        CHECK_EQ_STR(test, event.action.name, "add");
        CHECK_EQ_STR(test, event.action.surface_id, "skeleton");
        CHECK_EQ_STR(test, event.action.source_component_id, "add_button");
        CHECK_EQ_STR(test, event.action.timestamp, "1970-01-01T00:00:01.000Z");
        CHECK(test, event.action.has_context);
        check_span_eq(test, line, event.action.context, "{}");
        CHECK(test, !event.action.has_user_message);
        CHECK(test, !event.action.has_metadata);
        count++;
        start = end < total ? end + 1u : end;
    }
    CHECK_EQ_U64(test, count, 1u);
}

static void test_action_spans_and_unknown_member(ctest_t *test) {
    core_str_t line = core_str_from_cstr(
        "{\"version\":\"1.0\",\"action\":{\"name\":\"buy\",\"surfaceId\":\"shop\","
        "\"sourceComponentId\":\"btn\",\"timestamp\":\"2026-01-01T00:00:00Z\","
        "\"context\":{\"qty\":3,\"note\":\"hi\"},\"userMessage\":\"add three\","
        "\"metadata\":{\"src\":\"ui\"},\"futureField\":[1,2]}}\n");
    CHECK(test, a2ui_decode_line(&scratch, line, &event));
    CHECK_EQ_I64(test, event.kind, A2UI_IN_ACTION);
    CHECK(test, event.action.has_context);
    check_span_eq(test, line, event.action.context, "{\"qty\":3,\"note\":\"hi\"}");
    CHECK(test, event.action.has_user_message);
    check_span_eq(test, line, event.action.user_message, "\"add three\"");
    CHECK(test, event.action.has_metadata);
    check_span_eq(test, line, event.action.metadata, "{\"src\":\"ui\"}");
}

static void test_decode_error_lines(ctest_t *test) {
    core_str_t minimal = core_str_from_cstr(
        "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"path\":\"\","
        "\"message\":\"A message must be a JSON object\",\"extra\":42}}\n");
    CHECK(test, a2ui_decode_line(&scratch, minimal, &event));
    CHECK_EQ_I64(test, event.kind, A2UI_IN_ERROR);
    CHECK_EQ_STR(test, event.error.version, "1.0");
    CHECK_EQ_STR(test, event.error.code, "VALIDATION_FAILED");
    CHECK(test, !event.error.has_surface_id);
    CHECK(test, event.error.has_path);
    CHECK(test, !event.error.path_truncated);
    CHECK(test, !event.error.message_truncated);
    CHECK_EQ_STR(test, event.error.path, "");
    CHECK_EQ_STR(test, event.error.message, "A message must be a JSON object");

    core_str_t with_surface = core_str_from_cstr(
        "{\"version\":\"1.0\",\"error\":{\"code\":\"INTEGRITY_ERROR\",\"surfaceId\":\"main\","
        "\"path\":\"/root\",\"message\":\"Missing child\"}}\n");
    CHECK(test, a2ui_decode_line(&scratch, with_surface, &event));
    CHECK_EQ_I64(test, event.kind, A2UI_IN_ERROR);
    CHECK_EQ_STR(test, event.error.code, "INTEGRITY_ERROR");
    CHECK(test, event.error.has_surface_id);
    CHECK_EQ_STR(test, event.error.surface_id, "main");
    CHECK_EQ_STR(test, event.error.path, "/root");
    CHECK_EQ_STR(test, event.error.message, "Missing child");
}

static void test_other_client_message_kinds(ctest_t *test) {
    core_str_t fn_resp = core_str_from_cstr(
        "{\"version\":\"1.0\",\"rendererFunctionResponse\":{\"callId\":\"c1\",\"value\":true}}\n");
    CHECK(test, a2ui_decode_line(&scratch, fn_resp, &event));
    CHECK_EQ_I64(test, event.kind, A2UI_IN_RENDERER_FUNCTION_RESPONSE);
    CHECK_EQ_U64(test, event.raw_line.len, fn_resp.len - 1u);

    core_str_t agent_fn = core_str_from_cstr(
        "{\"version\":\"1.0\",\"callAgentFunction\":{\"name\":\"lookup\",\"args\":{}}}\n");
    CHECK(test, a2ui_decode_line(&scratch, agent_fn, &event));
    CHECK_EQ_I64(test, event.kind, A2UI_IN_CALL_AGENT_FUNCTION);
    CHECK_EQ_U64(test, event.raw_line.len, agent_fn.len - 1u);

    core_str_t wrapper = core_str_from_cstr(
        "{\"message\":{\"version\":\"1.0\",\"action\":{\"name\":\"a\"}},"
        "\"metadata\":{\"a2uiRendererDataModel\":{\"main\":{\"count\":1}}}}\n");
    CHECK(test, a2ui_decode_line(&scratch, wrapper, &event));
    CHECK_EQ_I64(test, event.kind, A2UI_IN_DATA_MODEL_WRAPPER);
    CHECK_EQ_U64(test, event.raw_line.len, wrapper.len - 1u);

    core_str_t bad_wrapper = core_str_from_cstr(
        "{\"message\":{},\"metadata\":{\"other\":{}}}\n");
    CHECK(test, !a2ui_decode_line(&scratch, bad_wrapper, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_MISSING_FIELD);
}

static void test_inbound_length_boundaries(ctest_t *test) {
    size_t len_a = build_padded_action(long_line, A2UI_MAX_INBOUND_LINE - 1u, false);
    CHECK(test, a2ui_decode_line(&scratch, (core_str_t){long_line, len_a}, &event));
    size_t len_b = build_padded_action(long_line, A2UI_MAX_INBOUND_LINE - 1u, true);
    CHECK(test, a2ui_decode_line(&scratch, (core_str_t){long_line, len_b}, &event));

    size_t len_c = build_padded_action(long_line, A2UI_MAX_INBOUND_LINE, false);
    CHECK(test, a2ui_decode_line(&scratch, (core_str_t){long_line, len_c}, &event));
    size_t len_d = build_padded_action(long_line, A2UI_MAX_INBOUND_LINE, true);
    CHECK(test, a2ui_decode_line(&scratch, (core_str_t){long_line, len_d}, &event));

    size_t len_e = build_padded_action(long_line, A2UI_MAX_INBOUND_LINE + 1u, false);
    CHECK(test, !a2ui_decode_line(&scratch, (core_str_t){long_line, len_e}, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_TOO_LONG);
    size_t len_f = build_padded_action(long_line, A2UI_MAX_INBOUND_LINE + 1u, true);
    CHECK(test, !a2ui_decode_line(&scratch, (core_str_t){long_line, len_f}, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_TOO_LONG);
}

static size_t format_action_with_field(char *dst, const char *field_name, size_t val_len) {
    static const char prefix[] = "{\"version\":\"1.0\",\"action\":{";
    size_t pos = sizeof prefix - 1u;
    memcpy(dst, prefix, pos);
    const char *keys[] = {"name", "surfaceId", "sourceComponentId", "timestamp"};
    for (size_t index = 0; index < 4u; index++) {
        if (index > 0) {
            dst[pos++] = ',';
        }
        size_t key_len = strlen(keys[index]);
        dst[pos++] = '"';
        memcpy(dst + pos, keys[index], key_len);
        pos += key_len;
        dst[pos++] = '"';
        dst[pos++] = ':';
        dst[pos++] = '"';
        size_t fill = strcmp(keys[index], field_name) == 0 ? val_len : 1u;
        memset(dst + pos, 'z', fill);
        pos += fill;
        dst[pos++] = '"';
    }
    memcpy(dst + pos, "}}\n", 3u);
    return pos + 3u;
}

static size_t build_error_line(char *dst, size_t path_len, size_t msg_len) {
    static const char err_head[] = "{\"version\":\"1.0\",\"error\":{\"code\":\"E\",\"path\":\"";
    static const char err_mid[] = "\",\"message\":\"";
    static const char err_tail[] = "\"}}\n";
    size_t pos = sizeof err_head - 1u;
    memcpy(dst, err_head, pos);
    memset(dst + pos, 'p', path_len);
    pos += path_len;
    memcpy(dst + pos, err_mid, sizeof err_mid - 1u);
    pos += sizeof err_mid - 1u;
    memset(dst + pos, 'm', msg_len);
    pos += msg_len;
    memcpy(dst + pos, err_tail, sizeof err_tail - 1u);
    return pos + sizeof err_tail - 1u;
}

static void test_action_field_cap(ctest_t *test) {
    size_t len_ok = format_action_with_field(long_line, "sourceComponentId", 255u);
    CHECK(test, a2ui_decode_line(&scratch, (core_str_t){long_line, len_ok}, &event));
    CHECK_EQ_U64(test, event.action.source_component_id_len, 255u);
    size_t len_over = format_action_with_field(long_line, "sourceComponentId", 256u);
    CHECK(test, !a2ui_decode_line(&scratch, (core_str_t){long_line, len_over}, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_BAD_FIELD);
}

static void test_error_field_truncation(ctest_t *test) {
    size_t len_exact = build_error_line(long_line, 256u, 255u);
    CHECK(test, a2ui_decode_line(&scratch, (core_str_t){long_line, len_exact}, &event));
    CHECK(test, !event.error.path_truncated);
    CHECK(test, !event.error.message_truncated);
    CHECK_EQ_U64(test, event.error.path_len, 256u);
    CHECK_EQ_U64(test, event.error.message_len, 255u);

    size_t len_cut = build_error_line(long_line, 257u, 260u);
    CHECK(test, a2ui_decode_line(&scratch, (core_str_t){long_line, len_cut}, &event));
    CHECK(test, event.error.path_truncated);
    CHECK(test, event.error.message_truncated);
    CHECK_EQ_U64(test, event.error.path_len, 256u);
    CHECK_EQ_U64(test, event.error.message_len, 255u);
}

static void test_error_field_overlong_truncation(ctest_t *test) {
    size_t len_over = build_error_line(long_line, 1u, 600u);
    CHECK(test, a2ui_decode_line(&scratch, (core_str_t){long_line, len_over}, &event));
    CHECK(test, !event.error.path_truncated);
    CHECK(test, event.error.message_truncated);
    CHECK_EQ_U64(test, event.error.message_len, 255u);
    memset(expected_fill, 'm', 255u);
    CHECK_EQ_MEM(test, event.error.message, event.error.message_len, expected_fill, 255u);

    size_t len_over_path = build_error_line(long_line, 600u, 1u);
    CHECK(test, a2ui_decode_line(&scratch, (core_str_t){long_line, len_over_path}, &event));
    CHECK(test, event.error.path_truncated);
    CHECK(test, !event.error.message_truncated);
    CHECK_EQ_U64(test, event.error.path_len, 256u);
    memset(expected_fill, 'p', 256u);
    CHECK_EQ_MEM(test, event.error.path, event.error.path_len, expected_fill, 256u);
}

static void test_refuse_invalid_lines(ctest_t *test) {
    CHECK(test, !a2ui_decode_line(&scratch, core_str_from_cstr(""), &event));
    CHECK_EQ_I64(test, event.kind, A2UI_IN_REFUSED);
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_EMPTY);
    CHECK(test, !a2ui_decode_line(&scratch, core_str_from_cstr("\n"), &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_EMPTY);
    CHECK(test, !a2ui_decode_line(&scratch, core_str_from_cstr("{bad\n"), &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_BAD_JSON);
    CHECK(test, !a2ui_decode_line(&scratch, core_str_from_cstr("[1,2,3]\n"), &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_NOT_OBJECT);
    CHECK(test, !a2ui_decode_line(&scratch, core_str_from_cstr("{\"version\":\"1.0\",\"bogus\":{}}\n"), &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_UNKNOWN_KIND);
    core_str_t bad_ver = core_str_from_cstr(
        "{\"version\":\"2.0\",\"error\":{\"code\":\"X\",\"message\":\"m\"}}\n");
    CHECK(test, !a2ui_decode_line(&scratch, bad_ver, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_BAD_VERSION);
}

static void test_refuse_bad_envelope(ctest_t *test) {
    CHECK(test, !a2ui_decode_line(&scratch, core_str_from_cstr("{\"version\":\"1.0\"}\n"), &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_MISSING_FIELD);
    core_str_t miss_msg = core_str_from_cstr("{\"version\":\"1.0\",\"error\":{\"code\":\"X\"}}\n");
    CHECK(test, !a2ui_decode_line(&scratch, miss_msg, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_MISSING_FIELD);
    core_str_t nul_id = core_str_from_cstr(
        "{\"version\":\"1.0\",\"action\":{\"name\":\"add\\u0000x\",\"surfaceId\":\"s\","
        "\"sourceComponentId\":\"c\",\"timestamp\":\"t\"}}\n");
    CHECK(test, !a2ui_decode_line(&scratch, nul_id, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_BAD_FIELD);
    core_str_t leading_nl = core_str_from_cstr(
        "\n{\"version\":\"1.0\",\"error\":{\"code\":\"X\",\"message\":\"m\"}}\n");
    CHECK(test, !a2ui_decode_line(&scratch, leading_nl, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_BAD_JSON);
    core_str_t dup_kind = core_str_from_cstr(
        "{\"version\":\"1.0\",\"action\":{\"name\":\"a\",\"surfaceId\":\"s\","
        "\"sourceComponentId\":\"c\",\"timestamp\":\"t\"},"
        "\"error\":{\"code\":\"X\",\"message\":\"m\"}}\n");
    CHECK(test, !a2ui_decode_line(&scratch, dup_kind, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_BAD_JSON);
    core_str_t trailing = core_str_from_cstr(
        "{\"version\":\"1.0\",\"action\":{\"name\":\"a\",\"surfaceId\":\"s\","
        "\"sourceComponentId\":\"c\",\"timestamp\":\"t\"}}\n{\"x\":1}\n");
    CHECK(test, !a2ui_decode_line(&scratch, trailing, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_BAD_JSON);
}

static void test_refuse_bad_utf8_and_surrogate(ctest_t *test) {
    static const unsigned char raw_bad_utf8[] = {'{', '"', 'v', '"', ':', 0xFF, '}', '\n'};
    core_str_t bad_line = {(const char *)raw_bad_utf8, sizeof raw_bad_utf8};
    CHECK(test, !a2ui_decode_line(&scratch, bad_line, &event));
    CHECK_EQ_I64(test, event.kind, A2UI_IN_REFUSED);
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_BAD_UTF8);
    CHECK_EQ_U64(test, event.error_offset, 5u);

    core_str_t lone_surrogate = core_str_from_cstr(
        "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"message\":\"\\ud800\"}}\n");
    CHECK(test, !a2ui_decode_line(&scratch, lone_surrogate, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_BAD_UTF8);

    CHECK(test, !a2ui_decode_line(NULL, core_str_from_cstr("{}\n"), &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_BAD_ARG);
    CHECK(test, !a2ui_decode_line(&scratch, core_str_from_cstr("{}\n"), NULL));
}

static void test_depth_limit(ctest_t *test) {
    static const char head[] = "{\"version\":\"1.0\",\"callAgentFunction\":";
    size_t pos = sizeof head - 1u;
    memcpy(long_line, head, pos);
    memset(long_line + pos, '[', 31u);
    pos += 31u;
    memset(long_line + pos, ']', 31u);
    pos += 31u;
    memcpy(long_line + pos, "}\n", 2u);
    pos += 2u;
    CHECK(test, a2ui_decode_line(&scratch, (core_str_t){long_line, pos}, &event));
    CHECK_EQ_I64(test, event.kind, A2UI_IN_CALL_AGENT_FUNCTION);

    pos = sizeof head - 1u;
    memset(long_line + pos, '[', 32u);
    pos += 32u;
    memset(long_line + pos, ']', 32u);
    pos += 32u;
    memcpy(long_line + pos, "}\n", 2u);
    pos += 2u;
    CHECK(test, !a2ui_decode_line(&scratch, (core_str_t){long_line, pos}, &event));
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_DEPTH);
}

CTEST_SUITE("a2uiwire_in",
            {"client_fixture_decodes_as_action", test_client_fixture_decodes_as_action},
            {"action_spans_and_unknown_member", test_action_spans_and_unknown_member},
            {"decode_error_lines", test_decode_error_lines},
            {"other_client_message_kinds", test_other_client_message_kinds},
            {"inbound_length_boundaries", test_inbound_length_boundaries},
            {"action_field_cap", test_action_field_cap},
            {"error_field_truncation", test_error_field_truncation},
            {"error_field_overlong_truncation", test_error_field_overlong_truncation},
            {"refuse_invalid_lines", test_refuse_invalid_lines},
            {"refuse_bad_envelope", test_refuse_bad_envelope},
            {"refuse_bad_utf8_and_surrogate", test_refuse_bad_utf8_and_surrogate},
            {"depth_limit", test_depth_limit})
