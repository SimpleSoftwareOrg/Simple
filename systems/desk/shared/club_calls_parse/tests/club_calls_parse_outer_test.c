#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "systems/desk/shared/club_calls_parse/club_calls_parse.h"

typedef struct ccp_test_outer_error_case {
    const char *text;
    uint64_t want;
} ccp_test_outer_error_case;

static _Alignas(8) unsigned char ccp_test_outer_text_room[32768];
static club_calls_outer_out ccp_test_outer_out;
static char ccp_test_outer_body[17000];

static const char ccp_test_outer_result_body[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}]}}";

static const char ccp_test_outer_text_prefix[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"";

static const char ccp_test_outer_text_suffix[] = "\"}]}}";

static const char ccp_test_outer_depth_prefix[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\",\"extra\":";

static const char ccp_test_outer_depth_suffix[] = "}]}}";

static bool ccp_test_outer_parse(const char *body, size_t len, size_t cap) {
    core_str_t text = {body, len};
    return club_calls_json_parse_outer(text, ccp_test_outer_text_room, cap, &ccp_test_outer_out);
}

static bool ccp_test_outer_parse_cstr(const char *body) {
    return ccp_test_outer_parse(body, strlen(body), sizeof ccp_test_outer_text_room);
}

static size_t ccp_test_outer_build_text_body(size_t count) {
    size_t prefix_len = sizeof ccp_test_outer_text_prefix - 1u;
    size_t suffix_len = sizeof ccp_test_outer_text_suffix - 1u;
    size_t total = prefix_len + count + suffix_len;
    if (total > sizeof ccp_test_outer_body) return 0u;
    memcpy(ccp_test_outer_body, ccp_test_outer_text_prefix, prefix_len);
    memset(ccp_test_outer_body + prefix_len, 'a', count);
    memcpy(ccp_test_outer_body + prefix_len + count, ccp_test_outer_text_suffix, suffix_len);
    return total;
}

static size_t ccp_test_outer_build_depth_body(size_t extra_arrays) {
    size_t prefix_len = sizeof ccp_test_outer_depth_prefix - 1u;
    size_t suffix_len = sizeof ccp_test_outer_depth_suffix - 1u;
    size_t total = prefix_len + extra_arrays * 2u + 1u + suffix_len;
    if (extra_arrays > 100u || total > sizeof ccp_test_outer_body) return 0u;
    memcpy(ccp_test_outer_body, ccp_test_outer_depth_prefix, prefix_len);
    memset(ccp_test_outer_body + prefix_len, '[', extra_arrays);
    ccp_test_outer_body[prefix_len + extra_arrays] = '0';
    memset(ccp_test_outer_body + prefix_len + extra_arrays + 1u, ']', extra_arrays);
    memcpy(ccp_test_outer_body + prefix_len + extra_arrays * 2u + 1u, ccp_test_outer_depth_suffix, suffix_len);
    return total;
}

static void ccp_test_outer_expect_rejected(ctest_t *test, const char *const *bodies, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        CHECK_EQ_U64(test, ccp_test_outer_parse_cstr(bodies[index]), 0u);
    }
}

static void ccp_test_outer_expect_classified(ctest_t *test, const ccp_test_outer_error_case *cases, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        core_str_t text = {cases[index].text, strlen(cases[index].text)};
        CHECK_EQ_U64(test, club_calls_classify_error(text), cases[index].want);
    }
}

static void ccp_test_outer_result_envelope(ctest_t *test) {
    CHECK_EQ_U64(test, ccp_test_outer_parse_cstr(ccp_test_outer_result_body), 1u);
    CHECK_EQ_U64(test, ccp_test_outer_out.is_error, 0u);
    CHECK_EQ_U64(test, ccp_test_outer_out.rpc_error, 0u);
    CHECK_EQ_U64(test, ccp_test_outer_out.err_code, 0u);
    CHECK_EQ_U64(test, ccp_test_outer_out.text.len, 2u);
    CHECK_EQ_MEM(test, ccp_test_outer_out.text.ptr, 2u, "{}", 2u);
}

static void ccp_test_outer_error_envelope(ctest_t *test) {
    static const char lease_lost[] = "{\"jsonrpc\":\"2.0\",\"error\":{\"code\":-32000,\"message\":\"lease_lost\"}}";
    static const char job_unknown[] = "{\"jsonrpc\":\"2.0\",\"error\":{\"message\":\"JOB UNKNOWN\"}}";
    static const char refused[] = "{\"jsonrpc\":\"2.0\",\"error\":{\"message\":\"other\"}}";
    static const char no_message[] = "{\"jsonrpc\":\"2.0\",\"error\":{\"code\":1}}";
    CHECK_EQ_U64(test, ccp_test_outer_parse_cstr(lease_lost), 1u);
    CHECK_EQ_U64(test, ccp_test_outer_out.rpc_error, 1u);
    CHECK_EQ_U64(test, ccp_test_outer_out.is_error, 0u);
    CHECK_EQ_U64(test, ccp_test_outer_out.err_code, 5u);
    CHECK_EQ_U64(test, ccp_test_outer_out.text.len, 0u);
    CHECK_EQ_U64(test, ccp_test_outer_parse_cstr(job_unknown), 1u);
    CHECK_EQ_U64(test, ccp_test_outer_out.err_code, 6u);
    CHECK_EQ_U64(test, ccp_test_outer_parse_cstr(refused), 1u);
    CHECK_EQ_U64(test, ccp_test_outer_out.err_code, 9u);
    CHECK_EQ_U64(test, ccp_test_outer_parse_cstr(no_message), 1u);
    CHECK_EQ_U64(test, ccp_test_outer_out.err_code, 9u);
}

static void ccp_test_outer_wrong_jsonrpc_version(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"1.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}]}}",
        "{\"jsonrpc\":\"2\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}]}}",
        "{\"jsonrpc\":2.0,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}]}}",
        "{\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}]}}",
    };
    ccp_test_outer_expect_rejected(test, bodies, sizeof bodies / sizeof bodies[0]);
}

static void ccp_test_outer_depth_limit_64(ctest_t *test) {
    size_t len = ccp_test_outer_build_depth_body(60u);
    CHECK_EQ_U64(test, len > 0u, 1u);
    CHECK_EQ_U64(test, ccp_test_outer_parse(ccp_test_outer_body, len, sizeof ccp_test_outer_text_room), 1u);
    CHECK_EQ_U64(test, ccp_test_outer_out.text.len, 2u);
    len = ccp_test_outer_build_depth_body(61u);
    CHECK_EQ_U64(test, len > 0u, 1u);
    CHECK_EQ_U64(test, ccp_test_outer_parse(ccp_test_outer_body, len, sizeof ccp_test_outer_text_room), 0u);
}

static void ccp_test_outer_text_limit_16384(ctest_t *test) {
    size_t len = ccp_test_outer_build_text_body(16384u);
    CHECK_EQ_U64(test, len > 0u, 1u);
    CHECK_EQ_U64(test, ccp_test_outer_parse(ccp_test_outer_body, len, sizeof ccp_test_outer_text_room), 1u);
    CHECK_EQ_U64(test, ccp_test_outer_out.text.len, 16384u);
    CHECK_EQ_U64(test, (unsigned char)ccp_test_outer_out.text.ptr[0], 'a');
    CHECK_EQ_U64(test, (unsigned char)ccp_test_outer_out.text.ptr[16383], 'a');
    len = ccp_test_outer_build_text_body(16385u);
    CHECK_EQ_U64(test, len > 0u, 1u);
    CHECK_EQ_U64(test, ccp_test_outer_parse(ccp_test_outer_body, len, sizeof ccp_test_outer_text_room), 0u);
}

static void ccp_test_outer_duplicate_keys_rejected(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}]},\"result\":{}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{},\"error\":{\"message\":\"x\"}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}],\"isError\":false,\"isError\":false}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"type\":\"text\",\"text\":\"{}\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\",\"text\":\"x\"}]}}",
    };
    ccp_test_outer_expect_rejected(test, bodies, sizeof bodies / sizeof bodies[0]);
}

static void ccp_test_outer_is_error_flag(ctest_t *test) {
    static const char true_body[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"lease_lost\"}],\"isError\":true}}";
    static const char false_body[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}],\"isError\":false}}";
    static const char bad_body[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}],\"isError\":1}}";
    CHECK_EQ_U64(test, ccp_test_outer_parse_cstr(true_body), 1u);
    CHECK_EQ_U64(test, ccp_test_outer_out.is_error, 1u);
    CHECK_EQ_U64(test, ccp_test_outer_out.rpc_error, 0u);
    CHECK_EQ_U64(test, ccp_test_outer_out.text.len, 10u);
    CHECK_EQ_U64(test, ccp_test_outer_parse_cstr(false_body), 1u);
    CHECK_EQ_U64(test, ccp_test_outer_out.is_error, 0u);
    CHECK_EQ_U64(test, ccp_test_outer_parse_cstr(bad_body), 0u);
}

static void ccp_test_outer_missing_or_wrong_fields_rejected(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"text\":\"{}\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"image\",\"text\":\"{}\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":1}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{}}",
        "{\"jsonrpc\":\"2.0\"}",
        "{\"jsonrpc\":\"2.0\",\"result\":[]}",
    };
    ccp_test_outer_expect_rejected(test, bodies, sizeof bodies / sizeof bodies[0]);
}

static void ccp_test_outer_text_room_capacity_checked(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    core_str_t result = {ccp_test_outer_result_body, sizeof ccp_test_outer_result_body - 1u};
    CHECK_EQ_U64(test, ccp_test_outer_parse_cstr(ccp_test_outer_result_body), 1u);
    CHECK_EQ_U64(test, ccp_test_outer_parse(ccp_test_outer_result_body, sizeof ccp_test_outer_result_body - 1u, 32767u), 0u);
    CHECK_EQ_U64(test, ccp_test_outer_parse(ccp_test_outer_result_body, sizeof ccp_test_outer_result_body - 1u, 32768u), 1u);
    CHECK_EQ_U64(test, club_calls_json_parse_outer(empty, ccp_test_outer_text_room, 32768u, &ccp_test_outer_out), 0u);
    CHECK_EQ_U64(test, club_calls_json_parse_outer(result, NULL, 32768u, &ccp_test_outer_out), 0u);
}

static void ccp_test_outer_classify_error_known_classes(ctest_t *test) {
    static const ccp_test_outer_error_case cases[] = {
        {"lease_lost", 5u},
        {"wrong_lease", 5u},
        {"lease_expired", 5u},
        {"lease lost", 5u},
        {"job_unknown", 6u},
        {"unknown_job", 6u},
        {"not_found", 6u},
        {"job unknown", 6u},
        {"not_allowed", 7u},
        {"unauthorized", 7u},
        {"not allowed", 7u},
    };
    ccp_test_outer_expect_classified(test, cases, sizeof cases / sizeof cases[0]);
}

static void ccp_test_outer_classify_error_case_and_default(ctest_t *test) {
    static const char *const texts[] = {"Lease_Lost", "prefix JOB UNKNOWN suffix", "NOT_ALLOWED", "other"};
    static const uint64_t wants[] = {5u, 6u, 7u, 9u};
    for (size_t index = 0u; index < sizeof texts / sizeof texts[0]; index++) {
        core_str_t text = {texts[index], strlen(texts[index])};
        CHECK_EQ_U64(test, club_calls_classify_error(text), wants[index]);
    }
    CHECK_EQ_U64(test, club_calls_classify_error((core_str_t){NULL, 0}), 9u);
    CHECK_EQ_U64(test, club_calls_classify_error(core_str_from_cstr("")), 9u);
}

static void ccp_test_outer_post_that_may_not_go_out(ctest_t *test) {
    static const ccp_test_outer_error_case cases[] = {
        {"bad_content", 1u},
        {"bad_content: something new", 1u},
        {"bad_content: the post was withdrawn", 2u},
        {"bad_content: the event was cancelled", 3u},
        {"bad_content: the event moved", 4u},
        {"bad_content: the event is gone", 5u},
        {"bad_content: the event is over", 6u},
        {"bad_content: the event is not public", 7u},
        {"bad_content: nobody has approved this post", 8u},
        {"bad_content: the post changed after the approval", 9u},
        {"bad_content: the channel is switched off", 10u},
        {"bad_content: the post is already closed", 11u},
        {"bad_content: the post is not known here", 12u},
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        core_str_t text = {cases[index].text, strlen(cases[index].text)};
        CHECK_EQ_U64(test, club_calls_classify_error(text), 10u);
        CHECK_EQ_U64(test, club_calls_refusal_why(text), cases[index].want);
    }
}

static void ccp_test_outer_other_refusals_have_no_why(ctest_t *test) {
    static const char *const texts[] = {"lease_lost", "withdrawn", "not_found: the event moved", ""};
    for (size_t index = 0u; index < sizeof texts / sizeof texts[0]; index++) {
        CHECK_EQ_U64(test, club_calls_refusal_why(core_str_from_cstr(texts[index])), 0u);
    }
    CHECK_EQ_U64(test, club_calls_refusal_why((core_str_t){NULL, 0}), 0u);
}

static void ccp_test_outer_narrowing_helpers_limits(ctest_t *test) {
    static const uint8_t zeros[4] = {0u, 0u, 0u, 0u};
    static const uint8_t mixed[4] = {0u, 0u, 1u, 0u};
    CHECK_EQ_U64(test, club_calls_u8_of(0u), 0u);
    CHECK_EQ_U64(test, club_calls_u8_of(255u), 255u);
    CHECK_EQ_U64(test, club_calls_u8_of(256u), 0u);
    CHECK_EQ_U64(test, club_calls_u16_of(0u), 0u);
    CHECK_EQ_U64(test, club_calls_u16_of(65535u), 65535u);
    CHECK_EQ_U64(test, club_calls_u16_of(65536u), 0u);
    CHECK_EQ_U64(test, club_calls_u32_of(0u), 0u);
    CHECK_EQ_U64(test, club_calls_u32_of(4294967295u), 4294967295u);
    CHECK_EQ_U64(test, club_calls_u32_of((size_t)4294967296ULL), 0u);
    CHECK_EQ_U64(test, club_calls_all_zero(zeros, 4u), 1u);
    CHECK_EQ_U64(test, club_calls_all_zero(mixed, 4u), 0u);
    CHECK_EQ_U64(test, club_calls_all_zero(zeros, 0u), 1u);
    CHECK_EQ_U64(test, club_calls_all_zero(NULL, 0u), 1u);
}

CTEST_SUITE("club_calls_parse_outer",
            {"outer_result_envelope", ccp_test_outer_result_envelope},
            {"outer_error_envelope", ccp_test_outer_error_envelope},
            {"outer_wrong_jsonrpc_version", ccp_test_outer_wrong_jsonrpc_version},
            {"outer_depth_limit_64", ccp_test_outer_depth_limit_64},
            {"outer_text_limit_16384", ccp_test_outer_text_limit_16384},
            {"outer_duplicate_keys_rejected", ccp_test_outer_duplicate_keys_rejected},
            {"outer_is_error_flag", ccp_test_outer_is_error_flag},
            {"outer_missing_or_wrong_fields_rejected", ccp_test_outer_missing_or_wrong_fields_rejected},
            {"outer_text_room_capacity_checked", ccp_test_outer_text_room_capacity_checked},
            {"outer_classify_error_known_classes", ccp_test_outer_classify_error_known_classes},
            {"outer_classify_error_case_and_default", ccp_test_outer_classify_error_case_and_default},
            {"outer_post_that_may_not_go_out", ccp_test_outer_post_that_may_not_go_out},
            {"outer_other_refusals_have_no_why", ccp_test_outer_other_refusals_have_no_why},
            {"outer_narrowing_helpers_limits", ccp_test_outer_narrowing_helpers_limits})
