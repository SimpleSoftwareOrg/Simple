#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/baoread/baoread.h"

enum { BODY_BYTES = 4096, STEP_MOST = 7 };

static baoread reader;
static char body[BODY_BYTES];

static baoread_rc read_in_steps(baoread_want want, core_str_t text, size_t step) {
    if (!baoread_start(&reader, want)) return BAOREAD_BAD;
    for (size_t at = 0; at < text.len; at += step) {
        size_t len = text.len - at < step ? text.len - at : step;
        if (!baoread_feed(&reader, (core_str_t){text.ptr + at, len})) return BAOREAD_BAD;
    }
    return baoread_end(&reader);
}

static baoread_rc read_any(ctest_t *test, baoread_want want, const char *text) {
    core_str_t whole = core_str_from_cstr(text);
    baoread_rc first = read_in_steps(want, whole, BODY_BYTES);
    for (size_t step = 1; step <= STEP_MOST; step++) CHECK_EQ_I64(test, read_in_steps(want, whole, step), first);
    return first;
}

static bool text_is(const char *text) { return core_str_eq(baoread_text(&reader), core_str_from_cstr(text)); }

static core_str_t value_of(size_t signs) {
    static const char head[] = "{\"data\":{\"data\":{\"value\":\"";
    static const char tail[] = "\"}}}";
    memcpy(body, head, sizeof head - 1u);
    memset(body + sizeof head - 1u, 'k', signs);
    memcpy(body + sizeof head - 1u + signs, tail, sizeof tail - 1u);
    return (core_str_t){body, sizeof head + sizeof tail - 2u + signs};
}

static void t_the_seal_state_is_read(ctest_t *test) {
    CHECK_EQ_I64(test, read_any(test, BAOREAD_SEAL, "{\"type\":\"shamir\",\"initialized\":true,\"sealed\":true,\"t\":1}"), BAOREAD_OK);
    CHECK(test, baoread_locked(&reader));
    CHECK_EQ_I64(test, read_any(test, BAOREAD_SEAL, "{\"sealed\":false,\"n\":1,\"initialized\":true}"), BAOREAD_OK);
    CHECK(test, !baoread_locked(&reader));
}

static void t_a_store_that_was_never_set_up_is_locked(ctest_t *test) {
    CHECK_EQ_I64(test, read_any(test, BAOREAD_SEAL, "{\"initialized\":false,\"sealed\":false}"), BAOREAD_OK);
    CHECK(test, baoread_locked(&reader));
}

static void t_half_a_seal_state_is_bad(ctest_t *test) {
    CHECK_EQ_I64(test, read_any(test, BAOREAD_SEAL, "{\"sealed\":false}"), BAOREAD_BAD);
    CHECK(test, baoread_locked(&reader));
    CHECK_EQ_I64(test, read_any(test, BAOREAD_SEAL, "{\"initialized\":true}"), BAOREAD_BAD);
    CHECK_EQ_I64(test, read_any(test, BAOREAD_SEAL, "{\"initialized\":true,\"sealed\":\"no\"}"), BAOREAD_BAD);
    CHECK_EQ_I64(test, read_any(test, BAOREAD_SEAL, "{\"initialized\":true,\"sealed\":false,\"sealed\":false}"), BAOREAD_BAD);
}

static void t_the_token_is_read(ctest_t *test) {
    const char *answer = "{\"client_token\":\"wrong\",\"data\":{\"client_token\":\"wrong\"},\"auth\":{\"client_token\":\"b.made-up\",\"policies\":[\"x\"]}}";
    CHECK_EQ_I64(test, read_any(test, BAOREAD_TOKEN, answer), BAOREAD_OK);
    CHECK(test, text_is("b.made-up"));
    CHECK_EQ_I64(test, read_any(test, BAOREAD_TOKEN, "{\"auth\":null}"), BAOREAD_LACKS);
}

static void t_the_value_is_read_from_its_own_place_only(ctest_t *test) {
    const char *answer = "{\"value\":\"a\",\"data\":{\"value\":\"b\",\"metadata\":{\"value\":\"c\"},"
                         "\"data\":{\"other\":{\"value\":\"d\"},\"value\":\"right\"}}}";
    CHECK_EQ_I64(test, read_any(test, BAOREAD_VALUE, answer), BAOREAD_OK);
    CHECK(test, text_is("right"));
}

static void t_escapes_in_a_value_are_undone(ctest_t *test) {
    CHECK_EQ_I64(test, read_any(test, BAOREAD_VALUE, "{\"data\":{\"data\":{\"value\":\"a\\/\\u0062\\\"\"}}}"), BAOREAD_OK);
    CHECK(test, text_is("a/b\""));
}

static void t_an_empty_or_missing_value_is_lacking(ctest_t *test) {
    CHECK_EQ_I64(test, read_any(test, BAOREAD_VALUE, "{\"data\":{\"data\":{\"value\":\"\"}}}"), BAOREAD_LACKS);
    CHECK_EQ_I64(test, read_any(test, BAOREAD_VALUE, "{\"data\":{\"data\":{\"value\":null}}}"), BAOREAD_LACKS);
    CHECK_EQ_I64(test, read_any(test, BAOREAD_VALUE, "{\"data\":{\"data\":{\"key\":\"typed under another name\"}}}"), BAOREAD_LACKS);
    CHECK(test, baoread_text(&reader).ptr == NULL);
}

static void t_a_value_that_is_no_text_is_told_apart(ctest_t *test) {
    CHECK_EQ_I64(test, read_any(test, BAOREAD_VALUE, "{\"data\":{\"data\":{\"value\":12345}}}"), BAOREAD_OTHER_KIND);
    CHECK_EQ_I64(test, read_any(test, BAOREAD_VALUE, "{\"data\":{\"data\":{\"value\":[\"a\"]}}}"), BAOREAD_OTHER_KIND);
    CHECK_EQ_I64(test, read_any(test, BAOREAD_VALUE, "{\"data\":{\"data\":{\"value\":{\"value\":\"a\"}}}}"), BAOREAD_OTHER_KIND);
}

static void t_a_value_ends_at_1024_signs(ctest_t *test) {
    CHECK_EQ_I64(test, read_in_steps(BAOREAD_VALUE, value_of(BAOREAD_TEXT_MAX), 100), BAOREAD_OK);
    CHECK_EQ_U64(test, baoread_text(&reader).len, BAOREAD_TEXT_MAX);
    CHECK_EQ_I64(test, read_in_steps(BAOREAD_VALUE, value_of(BAOREAD_TEXT_MAX + 1), 100), BAOREAD_TOO_LONG);
    CHECK(test, baoread_text(&reader).ptr == NULL);
}

static void t_an_answer_without_the_fields_is_bad_not_empty(ctest_t *test) {
    static const char *const answers[] = {"true", "{}", "[]", "{\"data\":null}", "{\"data\":{\"data\":null}}", "{\"errors\":[]}"};
    for (size_t index = 0; index < sizeof answers / sizeof answers[0]; index++) {
        CHECK_EQ_I64(test, read_any(test, BAOREAD_VALUE, answers[index]), BAOREAD_BAD);
    }
}

static void t_what_is_not_json_is_bad(ctest_t *test) {
    static const char *const answers[] = {"", "<html>", "{\"data\":{\"data\":{\"value\":\"a\"}}", "{\"data\":{\"data\":{\"value\":\"a\"}}}x",
                                          "{\"data\":{\"data\":{\"value\":\"a\",\"value\":\"b\"}}}",
                                          "[[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]]"};
    for (size_t index = 0; index < sizeof answers / sizeof answers[0]; index++) {
        CHECK_EQ_I64(test, read_any(test, BAOREAD_VALUE, answers[index]), BAOREAD_BAD);
        CHECK(test, baoread_text(&reader).ptr == NULL);
    }
}

static void t_a_reader_is_refused_without_a_wish(ctest_t *test) {
    CHECK(test, !baoread_start(NULL, BAOREAD_SEAL));
    CHECK(test, !baoread_start(&reader, (baoread_want)0));
    CHECK(test, !baoread_start(&reader, (baoread_want)9));
    CHECK(test, !baoread_feed(NULL, (core_str_t){NULL, 0}));
    CHECK_EQ_I64(test, baoread_end(NULL), BAOREAD_BAD);
}

CTEST_SUITE("baoread",
            {"the_seal_state_is_read", t_the_seal_state_is_read},
            {"a_store_that_was_never_set_up_is_locked", t_a_store_that_was_never_set_up_is_locked},
            {"half_a_seal_state_is_bad", t_half_a_seal_state_is_bad},
            {"the_token_is_read", t_the_token_is_read},
            {"the_value_is_read_from_its_own_place_only", t_the_value_is_read_from_its_own_place_only},
            {"escapes_in_a_value_are_undone", t_escapes_in_a_value_are_undone},
            {"an_empty_or_missing_value_is_lacking", t_an_empty_or_missing_value_is_lacking},
            {"a_value_that_is_no_text_is_told_apart", t_a_value_that_is_no_text_is_told_apart},
            {"a_value_ends_at_1024_signs", t_a_value_ends_at_1024_signs},
            {"an_answer_without_the_fields_is_bad_not_empty", t_an_answer_without_the_fields_is_bad_not_empty},
            {"what_is_not_json_is_bad", t_what_is_not_json_is_bad},
            {"a_reader_is_refused_without_a_wish", t_a_reader_is_refused_without_a_wish})
