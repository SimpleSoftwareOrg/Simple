#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/resultsay/tests/resultsay_kit.h"

enum {
    CASE_QUICK = 5,
    CASE_FIVE_FILES = 6,
    NEEDLE_ROOM = 64
};

static testrows_row pair_rows[2];
static testrows_row single_row;
static char expected_room[128];

static core_str_t first_line_of(core_str_t text) {
    core_str_t line = text;
    (void)core_str_split_once(text, core_str_from_cstr("\n"), &line, NULL);
    return line;
}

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

static void check_first_line(ctest_t *test, buildask_verdict verdict, resultsay_where where, const char *word) {
    testrows_row error = resultsay_kit_error("lib/a/src/a.c", 12, 5, "boom");
    resultsay_result result = resultsay_kit_base();
    core_str_t line;
    core_buf_t into;
    result.judged.verdict = verdict;
    result.where = where;
    result.latest = 2207;
    result.errors = (resultsay_list){&error, 1};
    CHECK(test, core_buf_init(&into, expected_room, sizeof expected_room));
    core_buf_put_str(&into, core_str_from_cstr(word));
    core_buf_put_str(&into, core_str_from_cstr(" edit 7 on version 2201, first at lib/a/src/a.c:12:5"));
    line = first_line_of(resultsay_kit_say(&result));
    CHECK(test, core_str_starts_with(line, core_buf_str(&into)));
    result.edit_now = 9;
    CHECK(test, core_buf_init(&into, expected_room, sizeof expected_room));
    core_buf_put_str(&into, core_str_from_cstr(word));
    core_buf_put_str(&into, core_str_from_cstr(" edit 7 on version 2201 (you are at edit 9), first at lib/a/src/a.c:12:5"));
    line = first_line_of(resultsay_kit_say(&result));
    CHECK(test, core_str_starts_with(line, core_buf_str(&into)));
}

static void t_the_twelve_texts(ctest_t *test) {
    for (uint32_t number = 0; number < RESULTSAY_KIT_CASES; number++) {
        core_str_t got = resultsay_kit_say(&resultsay_kit_results[number]);
        core_str_t want = resultsay_kit_text(number);
        CHECK_EQ_U64(test, got.len, want.len);
        CHECK_EQ_MEM(test, got.ptr, got.len, want.ptr, want.len);
    }
}

static void t_the_first_line_is_enough(ctest_t *test) {
    check_first_line(test, BUILDASK_GREEN, RESULTSAY_AS_JUDGED, "GREEN");
    check_first_line(test, BUILDASK_RED, RESULTSAY_AS_JUDGED, "RED");
    check_first_line(test, BUILDASK_NOT_PROVEN, RESULTSAY_AS_JUDGED, "NOT PROVEN");
    check_first_line(test, BUILDASK_MACHINE_FAULT, RESULTSAY_AS_JUDGED, "MACHINE FAULT");
    check_first_line(test, BUILDASK_GREEN, RESULTSAY_NOT_ON_LATEST, "NOT ON THE LATEST");
    check_first_line(test, BUILDASK_GREEN, RESULTSAY_BOTH_CHANGED, "NOT ON THE LATEST");
    check_first_line(test, BUILDASK_RED, RESULTSAY_RED_BEFORE, "RED BEFORE YOU");
    check_first_line(test, BUILDASK_RED, RESULTSAY_NO_LONGER_COUNTS, "NO LONGER COUNTS");
}

static void check_pretend_word(ctest_t *test, const char *word) {
    char needle_room[NEEDLE_ROOM];
    core_buf_t into;
    core_str_t needle;
    testrows_row red;
    resultsay_result result = resultsay_kit_base();
    core_str_t rest;
    core_str_t line;
    size_t hits = 0;
    CHECK(test, core_buf_init(&into, needle_room, sizeof needle_room));
    core_buf_put_str(&into, core_str_from_cstr(word));
    core_buf_put_str(&into, core_str_from_cstr(" edit 7"));
    needle = core_buf_str(&into);
    red = resultsay_kit_test("simple://lib/a:a_test", "says", core_buf_cstr(&into));
    result.reds = (resultsay_list){&red, 1};
    rest = resultsay_kit_say(&result);
    CHECK(test, core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest));
    while (rest.len != 0u) {
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
            rest = (core_str_t){NULL, 0};
        }
        if (core_str_find(line, needle) != CORE_NPOS) {
            CHECK(test, core_str_starts_with(line, core_str_from_cstr("> ")));
            hits++;
        }
    }
    CHECK_EQ_U64(test, hits, 1u);
}

static void t_a_test_cannot_pretend_to_be_us(ctest_t *test) {
    static const char *const words[] = {
        "GREEN",
        "RED",
        "NOT PROVEN",
        "MACHINE FAULT",
        "NOT ON THE LATEST",
        "RED BEFORE YOU",
        "NO LONGER COUNTS",
        "error at",
        "fail",
        "pass",
        "crash",
        "timeout",
        "skip",
        "not_run",
        "left_out",
        "unknown",
        "red as before:",
        "changed on the latest:",
        "to go on: ws move",
        "green again",
        "still runs:",
        "not covered:",
        "left out:",
    };
    for (size_t place = 0; place < sizeof words / sizeof words[0]; place++) {
        check_pretend_word(test, words[place]);
    }
}

static void t_control_bytes_go(ctest_t *test) {
    testrows_row red = resultsay_kit_test("t", "n", "a\tb\033[2K\177\302\205c");
    resultsay_result result = resultsay_kit_base();
    core_str_t out;
    result.reds = (resultsay_list){&red, 1};
    out = resultsay_kit_say(&result);
    CHECK(test, core_str_find(out, core_str_from_cstr("\n> ab[2K?c\n")) != CORE_NPOS);
}

static void t_a_quick_result_says_what_it_did_not_cover(ctest_t *test) {
    resultsay_result quick = resultsay_kit_results[CASE_QUICK];
    resultsay_result judge = resultsay_kit_base();
    core_str_t out = resultsay_kit_say(&quick);
    CHECK(test, core_str_find(out, core_str_from_cstr("not covered: the packages that use lib/a; the sanitizer\n")) != CORE_NPOS);
    quick.not_covered = (core_str_t){NULL, 0};
    out = resultsay_kit_say(&quick);
    CHECK(test, core_str_find(out, core_str_from_cstr("not covered: the quick engine did not say what\n")) != CORE_NPOS);
    out = resultsay_kit_say(&judge);
    CHECK(test, core_str_find(out, core_str_from_cstr("not covered:")) == CORE_NPOS);
}

static void t_the_same_error_in_five_files_is_one_line(ctest_t *test) {
    resultsay_result result = resultsay_kit_base();
    core_str_t out = resultsay_kit_say(&resultsay_kit_results[CASE_FIVE_FILES]);
    CHECK_EQ_U64(test, count_lines_starting(out, "error at "), 1u);
    pair_rows[0] = resultsay_kit_error("a.c", 1, 0, "");
    pair_rows[1] = resultsay_kit_error("b.c", 1, 0, "");
    result.errors = (resultsay_list){pair_rows, 2};
    out = resultsay_kit_say(&result);
    CHECK_EQ_U64(test, count_lines_starting(out, "error at "), 2u);
}

static void t_a_place_without_a_name(ctest_t *test) {
    resultsay_result result = resultsay_kit_base();
    core_str_t out;
    single_row = resultsay_kit_error(NULL, 0, 0, "x");
    result.errors = (resultsay_list){&single_row, 1};
    out = resultsay_kit_say(&result);
    CHECK(test, core_str_find(out, core_str_from_cstr("error at a place without a name\n")) != CORE_NPOS);
    result = resultsay_kit_base();
    single_row = resultsay_kit_test(NULL, "name", "y");
    single_row.status = (testrows_status)0;
    result.reds = (resultsay_list){&single_row, 1};
    out = resultsay_kit_say(&result);
    CHECK(test, core_str_find(out, core_str_from_cstr("\nunknown name\n")) != CORE_NPOS);
    single_row.status = (testrows_status)9;
    out = resultsay_kit_say(&result);
    CHECK(test, core_str_find(out, core_str_from_cstr("\nunknown name\n")) != CORE_NPOS);
}

CTEST_SUITE("resultsay_text",
            {"the_twelve_texts", t_the_twelve_texts},
            {"the_first_line_is_enough", t_the_first_line_is_enough},
            {"a_test_cannot_pretend_to_be_us", t_a_test_cannot_pretend_to_be_us},
            {"control_bytes_go", t_control_bytes_go},
            {"a_quick_result_says_what_it_did_not_cover", t_a_quick_result_says_what_it_did_not_cover},
            {"the_same_error_in_five_files_is_one_line", t_the_same_error_in_five_files_is_one_line},
            {"a_place_without_a_name", t_a_place_without_a_name})
