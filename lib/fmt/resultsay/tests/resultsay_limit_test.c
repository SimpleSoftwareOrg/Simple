#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/resultsay/tests/resultsay_kit.h"

enum {
    MANY_ROWS = 80,
    ERROR_ROWS = 70,
    EDGE_ROWS = 5,
    LONG_TEXT = 504,
    FILE_ROOM = 512
};

static testrows_row many_rows[MANY_ROWS];
static char names_room[MANY_ROWS][16];
static char files_room[MANY_ROWS][FILE_ROOM];
static char texts_room[MANY_ROWS][LONG_TEXT];
static core_str_t many_files[ERROR_ROWS];
static resultsay_running many_running[ERROR_ROWS];
static char long_word[LONG_TEXT];
static char large_room[RESULTSAY_BYTES + 1];

static size_t count_lines_starting(core_str_t text, const char *prefix) {
    core_str_t rest = text;
    core_str_t line;
    core_str_t wanted = core_str_from_cstr(prefix);
    size_t count = 0;
    while (rest.len != 0u) {
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
            rest = (core_str_t){NULL, 0};
        }
        if (core_str_starts_with(line, wanted)) {
            count++;
        }
    }
    return count;
}

static core_str_t last_line_of(core_str_t text) {
    core_str_t rest = text;
    core_str_t line = {NULL, 0};
    while (rest.len != 0u) {
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
            rest = (core_str_t){NULL, 0};
        }
    }
    return line;
}

static core_str_t line_at(core_str_t text, size_t wanted) {
    core_str_t rest = text;
    core_str_t line = {NULL, 0};
    for (size_t index = 0; index <= wanted; index++) {
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
            return (core_str_t){NULL, 0};
        }
    }
    return line;
}

static void fill_two_digits(char *into, size_t number) {
    into[0] = (char)('0' + (number / 10u) % 10u);
    into[1] = (char)('0' + number % 10u);
    into[2] = '\0';
}

static void fill_repeat(char *into, char sign, size_t count) {
    memset(into, sign, count);
    into[count] = '\0';
}

static void t_eighty_reds_say_how_many_are_missing(ctest_t *test) {
    resultsay_result result = resultsay_kit_base();
    core_str_t out;
    for (size_t index = 0; index < MANY_ROWS; index++) {
        core_buf_t name_buf;
        core_buf_t text_buf;
        char digits[3];
        fill_two_digits(digits, index);
        CHECK(test, core_buf_init(&name_buf, names_room[index], sizeof names_room[index]));
        core_buf_put_str(&name_buf, core_str_from_cstr("case_"));
        core_buf_put_str(&name_buf, core_str_from_cstr(digits));
        CHECK(test, core_buf_init(&text_buf, texts_room[index], sizeof texts_room[index]));
        core_buf_put_str(&text_buf, core_str_from_cstr("want 0, got "));
        core_buf_put_str(&text_buf, core_str_from_cstr(digits));
        many_rows[index] = resultsay_kit_test("simple://lib/a:a_test", core_buf_cstr(&name_buf), core_buf_cstr(&text_buf));
    }
    result.reds = (resultsay_list){many_rows, MANY_ROWS};
    out = resultsay_kit_say(&result);
    CHECK_EQ_U64(test, out.len, 2711u);
    CHECK_EQ_U64(test, count_lines_starting(out, "fail "), 50u);
    CHECK(test, core_str_eq(last_line_of(out), core_str_from_cstr("left out: red 30; see all of it: ws results")));
}

static void t_seventy_errors_say_how_many_are_missing(ctest_t *test) {
    resultsay_result result = resultsay_kit_base();
    core_str_t out;
    for (size_t index = 0; index < ERROR_ROWS; index++) {
        core_buf_t file_buf;
        core_buf_t text_buf;
        char digits[3];
        fill_two_digits(digits, index);
        CHECK(test, core_buf_init(&file_buf, files_room[index], sizeof files_room[index]));
        core_buf_put_str(&file_buf, core_str_from_cstr("f"));
        core_buf_put_str(&file_buf, core_str_from_cstr(digits));
        core_buf_put_str(&file_buf, core_str_from_cstr(".c"));
        CHECK(test, core_buf_init(&text_buf, texts_room[index], sizeof texts_room[index]));
        core_buf_put_str(&text_buf, core_str_from_cstr("e"));
        core_buf_put_str(&text_buf, core_str_from_cstr(digits));
        many_rows[index] = resultsay_kit_error(core_buf_cstr(&file_buf), 1, 0, core_buf_cstr(&text_buf));
    }
    result.errors = (resultsay_list){many_rows, ERROR_ROWS};
    out = resultsay_kit_say(&result);
    CHECK_EQ_U64(test, out.len, 1540u);
    CHECK_EQ_U64(test, count_lines_starting(out, "error at "), 63u);
    CHECK(test, core_str_starts_with(last_line_of(out), core_str_from_cstr("left out: errors 7; ")));
}

static void t_an_error_that_just_fits(ctest_t *test) {
    resultsay_result result = resultsay_kit_base();
    core_str_t out;
    for (size_t index = 0; index < EDGE_ROWS; index++) {
        core_buf_t file_buf;
        CHECK(test, core_buf_init(&file_buf, files_room[index], sizeof files_room[index]));
        core_buf_put_str(&file_buf, core_str_from_cstr("f"));
        core_buf_put_u64(&file_buf, index);
        core_buf_put_str(&file_buf, core_str_from_cstr(".c"));
        texts_room[index][0] = (char)('0' + index);
        fill_repeat(texts_room[index] + 1, 'y', index < 4u ? 289u : 200u);
        many_rows[index] = resultsay_kit_error(core_buf_cstr(&file_buf), 1, 0, texts_room[index]);
    }
    result.errors = (resultsay_list){many_rows, EDGE_ROWS};
    out = resultsay_kit_say(&result);
    CHECK_EQ_U64(test, out.len, 1500u);
    CHECK(test, core_str_find(out, core_str_from_cstr("left out:")) == CORE_NPOS);
    fill_repeat(texts_room[4] + 1, 'y', 201u);
    many_rows[4].text = core_str_from_cstr(texts_room[4]);
    out = resultsay_kit_say(&result);
    CHECK(test, core_str_find(out, core_str_from_cstr("left out: errors 1")) != CORE_NPOS);
}

static void t_a_line_has_300_bytes(ctest_t *test) {
    resultsay_result result = resultsay_kit_base();
    core_str_t out;
    core_str_t quote;
    fill_repeat(texts_room[0], 'y', 298u);
    many_rows[0] = resultsay_kit_error("a.c", 0, 0, texts_room[0]);
    result.errors = (resultsay_list){many_rows, 1};
    out = resultsay_kit_say(&result);
    quote = line_at(out, 2);
    CHECK_EQ_U64(test, quote.len, 300u);
    CHECK(test, core_str_find(quote, core_str_from_cstr("...")) == CORE_NPOS);
    fill_repeat(texts_room[0], 'y', 299u);
    many_rows[0].text = core_str_from_cstr(texts_room[0]);
    out = resultsay_kit_say(&result);
    quote = line_at(out, 2);
    CHECK_EQ_U64(test, quote.len, 300u);
    CHECK(test, core_str_eq((core_str_t){quote.ptr + 294, 6}, core_str_from_cstr("yyy...")));
    CHECK(test, core_str_find(out, core_str_from_cstr("left out: cut lines 1")) != CORE_NPOS);
}

static void fill_largest_rows(ctest_t *test) {
    fill_repeat(long_word, 'x', 500u);
    for (size_t index = 0; index < ERROR_ROWS; index++) {
        core_buf_t file_buf;
        core_buf_t text_buf;
        CHECK(test, core_buf_init(&file_buf, files_room[index], sizeof files_room[index]));
        core_buf_put_str(&file_buf, core_str_from_cstr("f"));
        core_buf_put_u64(&file_buf, index);
        core_buf_put_str(&file_buf, core_str_from_cstr("/"));
        core_buf_put_str(&file_buf, core_str_from_cstr(long_word));
        CHECK(test, !core_buf_overflow(&file_buf));
        CHECK(test, core_buf_init(&text_buf, texts_room[index], sizeof texts_room[index]));
        core_buf_put_u64(&text_buf, index);
        core_buf_put_str(&text_buf, core_str_from_cstr(long_word));
        CHECK(test, !core_buf_overflow(&text_buf));
        many_rows[index] = resultsay_kit_test(long_word, long_word, core_buf_cstr(&text_buf));
        many_rows[index].file = core_buf_str(&file_buf);
        many_rows[index].line = UINT32_MAX;
        many_rows[index].column = UINT32_MAX;
        many_files[index] = core_str_from_cstr(long_word);
        many_running[index] = (resultsay_running){core_str_from_cstr(long_word), UINT64_MAX, true};
    }
}

static void t_the_largest_result_fits(ctest_t *test) {
    resultsay_result result = resultsay_kit_base();
    core_str_t out;
    const char *expected_last =
        "left out: errors 69, red 68, green 69, files 67, running 70, cut lines 12; see all of it: ws results";
    fill_largest_rows(test);
    result.where = RESULTSAY_NOT_ON_LATEST;
    result.engine_class = BUILDASK_QUICK;
    result.edit = UINT64_MAX;
    result.edit_now = UINT64_MAX - 1u;
    result.version = UINT64_MAX;
    result.latest = UINT64_MAX;
    result.still_red = UINT32_MAX;
    result.errors = (resultsay_list){many_rows, ERROR_ROWS};
    result.reds = (resultsay_list){many_rows, ERROR_ROWS};
    result.greens = (resultsay_list){many_rows, ERROR_ROWS};
    result.files = many_files;
    result.file_count = ERROR_ROWS;
    result.running = many_running;
    result.running_count = ERROR_ROWS;
    result.not_covered = core_str_from_cstr(long_word);
    out = resultsay_kit_say(&result);
    CHECK(test, out.len > 0u && out.len <= RESULTSAY_BYTES);
    CHECK_EQ_U64(test, out.len, 3757u);
    CHECK_EQ_U64(test, line_at(out, 0).len, RESULTSAY_LINE_BYTES);
    CHECK(test, core_str_eq(last_line_of(out), core_str_from_cstr(expected_last)));
}

static void t_a_small_buffer_stays_as_it_was(ctest_t *test) {
    char small[31];
    core_buf_t into;
    CHECK(test, core_buf_init(&into, small, 30));
    core_buf_put_char(&into, 'x');
    CHECK_EQ_U64(test, resultsay_write(&into, &resultsay_kit_results[0]), 0u);
    CHECK(test, core_str_eq(core_buf_str(&into), core_str_from_cstr("x")));
    CHECK(test, core_buf_init(&into, small, 31));
    core_buf_put_char(&into, 'x');
    CHECK_EQ_U64(test, resultsay_write(&into, &resultsay_kit_results[0]), 1u);
    CHECK_EQ_U64(test, core_buf_len(&into), 30u);
}

static void t_an_unknown_value_is_refused(ctest_t *test) {
    static const uint32_t bad_verdicts[] = {0, 5};
    static const uint32_t bad_wheres[] = {0, 6};
    core_buf_t into;
    resultsay_result result;
    for (size_t index = 0; index < 2u; index++) {
        result = resultsay_kit_base();
        result.judged.verdict = (buildask_verdict)bad_verdicts[index];
        CHECK(test, core_buf_init(&into, large_room, sizeof large_room));
        CHECK_EQ_U64(test, resultsay_write(&into, &result), 0u);
        CHECK_EQ_U64(test, core_buf_len(&into), 0u);
        result = resultsay_kit_base();
        result.where = (resultsay_where)bad_wheres[index];
        CHECK(test, core_buf_init(&into, large_room, sizeof large_room));
        CHECK_EQ_U64(test, resultsay_write(&into, &result), 0u);
        CHECK_EQ_U64(test, core_buf_len(&into), 0u);
    }
}

CTEST_SUITE("resultsay_limit",
            {"eighty_reds_say_how_many_are_missing", t_eighty_reds_say_how_many_are_missing},
            {"seventy_errors_say_how_many_are_missing", t_seventy_errors_say_how_many_are_missing},
            {"an_error_that_just_fits", t_an_error_that_just_fits},
            {"a_line_has_300_bytes", t_a_line_has_300_bytes},
            {"the_largest_result_fits", t_the_largest_result_fits},
            {"a_small_buffer_stays_as_it_was", t_a_small_buffer_stays_as_it_was},
            {"an_unknown_value_is_refused", t_an_unknown_value_is_refused})
