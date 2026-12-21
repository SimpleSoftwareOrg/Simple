#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram_answer/instagram_answer.h"

typedef struct instagram_refusal_error_box {
    uint64_t lead;
    instagram_graph_error value;
    unsigned char tail[16];
} instagram_refusal_error_box;

static instagram_parse_work instagram_refusal_error_work;
static instagram_refusal_error_box instagram_refusal_error_slot;
static const unsigned char instagram_refusal_error_tail[16] = "guard-tail-0002";

static void instagram_refusal_error_begin(void) {
    memset(&instagram_refusal_error_slot, 0, sizeof instagram_refusal_error_slot);
    instagram_refusal_error_slot.lead = 0x1234123412341234ULL;
    memcpy(instagram_refusal_error_slot.tail, instagram_refusal_error_tail, sizeof instagram_refusal_error_slot.tail);
}

static void instagram_refusal_error_guard(ctest_t *test) {
    CHECK_EQ_U64(test, instagram_refusal_error_slot.lead, 0x1234123412341234ULL);
    CHECK_EQ_MEM(test, instagram_refusal_error_slot.tail, sizeof instagram_refusal_error_slot.tail,
                 instagram_refusal_error_tail, 16);
}

static bool instagram_refusal_error_call(core_str_t body) {
    instagram_refusal_error_begin();
    return instagram_parse_graph_error(body, &instagram_refusal_error_work, &instagram_refusal_error_slot.value);
}

static core_str_t instagram_refusal_overlong_code_body(void) {
    static const char header[] = "{\"error\":{\"code\":";
    static const char footer[] = "}}";
    static char body[9040];
    size_t header_len = strlen(header);
    size_t footer_len = strlen(footer);
    memcpy(body, header, header_len);
    memset(body + header_len, '9', 9001);
    memcpy(body + header_len + 9001, footer, footer_len);
    return (core_str_t){body, header_len + 9001 + footer_len};
}

static core_str_t instagram_refusal_long_message_body(void) {
    static const char header[] = "{\"error\":{\"code\":100,\"message\":\"";
    static const char footer[] = "\"}}";
    static char body[220];
    size_t header_len = strlen(header);
    size_t footer_len = strlen(footer);
    memcpy(body, header, header_len);
    memset(body + header_len, 'a', 130);
    memcpy(body + header_len + 130, footer, footer_len);
    return (core_str_t){body, header_len + 130 + footer_len};
}

static void t_refuse_graph_error_empty(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_null_pointer(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call((core_str_t){NULL, 3}));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_null_work(ctest_t *test) {
    instagram_refusal_error_begin();
    CHECK(test, !instagram_parse_graph_error(core_str_from_cstr("{\"error\":{}}"), NULL,
                                             &instagram_refusal_error_slot.value));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_loop_error(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"a\":}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_duplicate_error(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":{},\"error\":{}}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_non_object_number(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":5}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_non_object_array(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":[]}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_non_object_string(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":\"x\"}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_non_object_literal(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":null}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_duplicate_code(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":{\"code\":1,\"code\":2}}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_duplicate_subcode(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(
        core_str_from_cstr("{\"error\":{\"error_subcode\":1,\"error_subcode\":2}}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_code_string(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":{\"code\":\"1\"}}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_subcode_string(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":{\"error_subcode\":\"1\"}}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_code_negative(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":{\"code\":-1}}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_subcode_negative(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":{\"error_subcode\":-1}}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_code_object(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":{\"code\":{}}}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_message_literal(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(core_str_from_cstr("{\"error\":{\"code\":100,\"message\":true}}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_refuse_graph_error_code_overlong_number(ctest_t *test) {
    CHECK(test, !instagram_refusal_error_call(instagram_refusal_overlong_code_body()));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 1);
    instagram_refusal_error_guard(test);
}

static void t_accept_graph_error_message_number(ctest_t *test) {
    CHECK(test, instagram_refusal_error_call(core_str_from_cstr("{\"error\":{\"code\":100,\"message\":5}}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.valid_object, 1);
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.has_code, 1);
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.msg_bytes, 0);
    instagram_refusal_error_guard(test);
}

static void t_accept_graph_error_duplicate_message(ctest_t *test) {
    CHECK(test, instagram_refusal_error_call(core_str_from_cstr(
        "{\"error\":{\"code\":100,\"message\":\"first\",\"message\":\"second\"}}")));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.msg_bytes, 5);
    CHECK_EQ_MEM(test, instagram_refusal_error_slot.value.message, 5, "first", 5);
    instagram_refusal_error_guard(test);
}

static void t_graph_error_message_truncated_at_128(ctest_t *test) {
    CHECK(test, instagram_refusal_error_call(instagram_refusal_long_message_body()));
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_error_slot.value.msg_bytes, 128);
    CHECK_EQ_U64(test, (unsigned char)instagram_refusal_error_slot.value.message[127], 'a');
    instagram_refusal_error_guard(test);
}

CTEST_SUITE("instagram_refusal_error",
            {"refuse_graph_error_empty", t_refuse_graph_error_empty},
            {"refuse_graph_error_null_pointer", t_refuse_graph_error_null_pointer},
            {"refuse_graph_error_null_work", t_refuse_graph_error_null_work},
            {"refuse_graph_error_loop_error", t_refuse_graph_error_loop_error},
            {"refuse_graph_error_duplicate_error", t_refuse_graph_error_duplicate_error},
            {"refuse_graph_error_non_object_number", t_refuse_graph_error_non_object_number},
            {"refuse_graph_error_non_object_array", t_refuse_graph_error_non_object_array},
            {"refuse_graph_error_non_object_string", t_refuse_graph_error_non_object_string},
            {"refuse_graph_error_non_object_literal", t_refuse_graph_error_non_object_literal},
            {"refuse_graph_error_duplicate_code", t_refuse_graph_error_duplicate_code},
            {"refuse_graph_error_duplicate_subcode", t_refuse_graph_error_duplicate_subcode},
            {"refuse_graph_error_code_string", t_refuse_graph_error_code_string},
            {"refuse_graph_error_subcode_string", t_refuse_graph_error_subcode_string},
            {"refuse_graph_error_code_negative", t_refuse_graph_error_code_negative},
            {"refuse_graph_error_subcode_negative", t_refuse_graph_error_subcode_negative},
            {"refuse_graph_error_code_object", t_refuse_graph_error_code_object},
            {"refuse_graph_error_message_literal", t_refuse_graph_error_message_literal},
            {"refuse_graph_error_code_overlong_number", t_refuse_graph_error_code_overlong_number},
            {"accept_graph_error_message_number", t_accept_graph_error_message_number},
            {"accept_graph_error_duplicate_message", t_accept_graph_error_duplicate_message},
            {"graph_error_message_truncated_at_128", t_graph_error_message_truncated_at_128})
