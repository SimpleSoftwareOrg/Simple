/* Tests for jstr/jstr.h that only exercise the JSTR_E_LIMIT refusal, in a binary of their own: a decoder that
 * reports this refusal wrongly must fail a check here (no input below is malformed), instead of looping or
 * crashing on a malformed-input test of the main suite. Public header only. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jstr/jstr.h"

#define MARK ((size_t)0x1234)

typedef struct lim_t {
    jstr_err_t e;
    size_t end, len, err;
} lim_t;

typedef struct limit_input_t {
    const char *text;
    size_t start;
    size_t max;
} limit_input_t;

static lim_t decode(limit_input_t input, char *dst) {
    jstr_span_t span;
    jstr_result_t out = {MARK, MARK, MARK};
    lim_t r;
    span.s = (const unsigned char *)input.text;
    span.n = strlen(input.text);
    r.e = jstr_decode(span, input.start, input.max, (jstr_output_t){dst, &out});
    r.end = out.end;
    r.len = out.out_len;
    r.err = out.err;
    return r;
}

static void want_limit(ctest_t *t, limit_input_t input, size_t at) {
    char dst[32];
    lim_t a = decode(input, NULL);
    lim_t b = decode(input, dst);
    CHECK_EQ_I64(t, a.e, JSTR_E_LIMIT);
    CHECK_EQ_U64(t, a.err, at);
    CHECK_EQ_U64(t, a.end, MARK);
    CHECK_EQ_U64(t, a.len, MARK);
    CHECK_EQ_I64(t, b.e, JSTR_E_LIMIT);
    CHECK_EQ_U64(t, b.err, at);
    CHECK_EQ_U64(t, b.end, MARK);
    CHECK_EQ_U64(t, b.len, MARK);
}

static void want_ok(ctest_t *t, limit_input_t input, size_t end, size_t len) {
    lim_t a = decode(input, NULL);
    CHECK_EQ_I64(t, a.e, JSTR_OK);
    CHECK_EQ_U64(t, a.end, end);
    CHECK_EQ_U64(t, a.len, len);
    CHECK_EQ_U64(t, a.err, MARK);
}

static void t_limit_offset_is_opening_quote(ctest_t *t) {
    want_limit(t, (limit_input_t){"\"a\"", 0, 0}, 0);
    want_limit(t, (limit_input_t){"\"abc\"", 0, 2}, 0);
    want_limit(t, (limit_input_t){"xx\"abc\"", 2, 2}, 2);
    want_limit(t, (limit_input_t){"\"\\u00e9\"", 0, 1}, 0);
    want_limit(t, (limit_input_t){"\"\\ud83d\\ude00\"", 0, 3}, 0);
}

static void t_limit_boundary(ctest_t *t) {
    want_ok(t, (limit_input_t){"\"\"", 0, 0}, 2, 0);
    want_ok(t, (limit_input_t){"\"abc\"", 0, 3}, 5, 3);
    want_ok(t, (limit_input_t){"xx\"abc\"", 2, 3}, 7, 3);
    want_ok(t, (limit_input_t){"\"\\u00e9\"", 0, 2}, 8, 2);
    want_ok(t, (limit_input_t){"\"\\ud83d\\ude00\"", 0, 4}, 14, 4);
}

CTEST_SUITE("jstr_limit",
    {"limit_offset_is_opening_quote", t_limit_offset_is_opening_quote},
    {"limit_boundary", t_limit_boundary})
