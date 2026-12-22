#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/deskimage/base/deskimage_base.h"

static deskimage_error dibase_test_error_state;
static char dibase_test_error_repr_buffer[256];

static int64_t dibase_test_error_flag(bool value) {
    return value ? 1 : 0;
}

static void dibase_test_error_repr_is(ctest_t *test, core_str_t value, const char *expected) {
    core_buf_t buffer;
    bool initialized = core_buf_init(&buffer, dibase_test_error_repr_buffer,
                                     sizeof dibase_test_error_repr_buffer);
    CHECK_EQ_I64(test, dibase_test_error_flag(initialized), 1);
    deskimage_put_repr(&buffer, value);
    CHECK_EQ_I64(test, dibase_test_error_flag(core_buf_overflow(&buffer)), 0);
    CHECK_EQ_STR(test, core_buf_cstr(&buffer), expected);
}

static void dibase_test_error_start_helpers_write_prefixes_and_set_flag(ctest_t *test) {
    core_buf_t buffer;
    deskimage_error_clear(&dibase_test_error_state);
    deskimage_error_start_line(&dibase_test_error_state, &buffer, "fixture.playbook", 12u);
    core_buf_put_str(&buffer, core_str_from_cstr("bad line"));
    CHECK_EQ_I64(test, dibase_test_error_flag(dibase_test_error_state.set), 1);
    CHECK_EQ_STR(test, dibase_test_error_state.text, "fixture.playbook:12: bad line");
    deskimage_error_start_file(&dibase_test_error_state, &buffer, "fixture.playbook");
    core_buf_put_str(&buffer, core_str_from_cstr("bad file"));
    CHECK_EQ_I64(test, dibase_test_error_flag(dibase_test_error_state.set), 1);
    CHECK_EQ_STR(test, dibase_test_error_state.text, "fixture.playbook: bad file");
    deskimage_error_start_bare(&dibase_test_error_state, &buffer);
    core_buf_put_str(&buffer, core_str_from_cstr("bad bare"));
    CHECK_EQ_I64(test, dibase_test_error_flag(dibase_test_error_state.set), 1);
    CHECK_EQ_STR(test, dibase_test_error_state.text, "bad bare");
}

static void dibase_test_error_text_helpers_append_text_and_return_false(ctest_t *test) {
    bool result = deskimage_error_text_line(&dibase_test_error_state, "fixture.playbook", 9u, "bad text");
    CHECK_EQ_I64(test, dibase_test_error_flag(result), 0);
    CHECK_EQ_I64(test, dibase_test_error_flag(dibase_test_error_state.set), 1);
    CHECK_EQ_STR(test, dibase_test_error_state.text, "fixture.playbook:9: bad text");
    result = deskimage_error_file_text(&dibase_test_error_state, "fixture.playbook", "bad file");
    CHECK_EQ_I64(test, dibase_test_error_flag(result), 0);
    CHECK_EQ_I64(test, dibase_test_error_flag(dibase_test_error_state.set), 1);
    CHECK_EQ_STR(test, dibase_test_error_state.text, "fixture.playbook: bad file");
    result = deskimage_error_bare_text(&dibase_test_error_state, "bad bare");
    CHECK_EQ_I64(test, dibase_test_error_flag(result), 0);
    CHECK_EQ_I64(test, dibase_test_error_flag(dibase_test_error_state.set), 1);
    CHECK_EQ_STR(test, dibase_test_error_state.text, "bad bare");
}

static void dibase_test_error_clear_empties_text_and_clears_flag(ctest_t *test) {
    bool result = deskimage_error_bare_text(&dibase_test_error_state, "old text");
    CHECK_EQ_I64(test, dibase_test_error_flag(result), 0);
    CHECK_EQ_I64(test, dibase_test_error_flag(dibase_test_error_state.set), 1);
    deskimage_error_clear(&dibase_test_error_state);
    CHECK_EQ_I64(test, dibase_test_error_flag(dibase_test_error_state.set), 0);
    CHECK_EQ_STR(test, dibase_test_error_state.text, "");
    deskimage_error_clear(NULL);
}

static void dibase_test_error_put_repr_quotes_and_escapes_bytes(ctest_t *test) {
    dibase_test_error_repr_is(test, core_str_from_cstr("abc"), "'abc'");
    dibase_test_error_repr_is(test, (core_str_t){NULL, 0}, "''");
    dibase_test_error_repr_is(test, core_str_from_cstr("don't"), "\"don't\"");
    dibase_test_error_repr_is(test, core_str_from_cstr("say \"hi\""), "'say \"hi\"'");
    dibase_test_error_repr_is(test, core_str_from_cstr("a'b\"c"), "'a\\'b\"c'");
    dibase_test_error_repr_is(test, core_str_from_cstr("a\\b"), "'a\\\\b'");
    dibase_test_error_repr_is(test, core_str_from_cstr("a\nb\tc\rd"), "'a\\nb\\tc\\rd'");
    dibase_test_error_repr_is(test, core_str_from_cstr("\x01\x7f\xff"), "'\\x01\\x7f\\xff'");
    dibase_test_error_repr_is(test, (core_str_t){"a\0b", 3}, "'a\\x00b'");
}

CTEST_SUITE("deskimage_base_error",
    {"start_helpers_write_prefixes_and_set_flag",
     dibase_test_error_start_helpers_write_prefixes_and_set_flag},
    {"text_helpers_append_text_and_return_false",
     dibase_test_error_text_helpers_append_text_and_return_false},
    {"clear_empties_text_and_clears_flag", dibase_test_error_clear_empties_text_and_clears_flag},
    {"put_repr_quotes_and_escapes_bytes", dibase_test_error_put_repr_quotes_and_escapes_bytes})
