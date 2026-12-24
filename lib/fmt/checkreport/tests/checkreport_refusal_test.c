#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/checkreport/tests/checkreportkit.h"

enum { END_LINE = 16, SINGLES = 6, FIRST_NEW = 10 };

#define COUNT(list) (sizeof(list) / sizeof((list)[0]))
#define FIRST_FILE "3132333435363738393a3b3c3d3e3f404142434445464748494a4b4c4d4e4f50"

typedef struct swap {
    const char *old;
    const char *fresh;
    uint32_t line;
} swap;

static checkreportkit_text sample;
static checkreportkit_text changed;
static checkreport report;

static core_str_t whole(void) {
    checkreportkit_sample(&report);
    return checkreportkit_write(&sample, &report);
}

static void refuse_all(ctest_t *test, const swap *swaps, size_t count, checkreport_reason wanted) {
    for (size_t place = 0; place < count; place++) {
        core_str_t written = checkreportkit_with(&changed, whole(), swaps[place].old, swaps[place].fresh);
        CHECK(test, written.len > 0u);
        CHECK(test, checkreportkit_refused(written, wanted, swaps[place].line));
    }
}

static void t_the_first_line_is_the_version(ctest_t *test) {
    static const swap swaps[] = {
        {"report 1\n", "report 2\n", 1}, {"report 1\n", "report 10\n", 1}, {"report 1\n", "report 1 \n", 1},
        {"report 1\n", "\nreport 1\n", 1},
        {"report 1\n", "", 1},
    };
    refuse_all(test, swaps, COUNT(swaps), CHECKREPORT_BAD_VERSION);
}

static void t_an_unknown_word_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"check ", "checks ", 2}, {"check ", "Check ", 2}, {"find ", " find ", 8}, {"tool ", "report 1\ntool ", 4},
        {"tool ", "\ntool ", 4}, {"file ", "files ", 14},
    };
    refuse_all(test, swaps, COUNT(swaps), CHECKREPORT_UNKNOWN_WORD);
}

static void t_a_bad_head_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"check examples", "check", 2}, {"check examples", "check ", 2}, {"check examples", "check two words", 2},
        {"input 1112", "input 111", 3},
        {"input 1112", "input 11121", 3}, {"191a1b", "191A1b", 3}, {"191a1b", "191g1b", 3},
        {"tool designtests 4 of today", "tool ", 4},
        {"designtests", "design\ttests", 4}, {"expected 4", "expected 04", 5}, {"expected 4", "expected -4", 5},
        {"expected 4", "expected 4294967296", 5},
        {"covered 4", "covered ", 6}, {"covered 4", "covered 4 ", 6}, {"finds 1", "finds one", 7},
        {"finds 1", "finds 01", 7},
    };
    refuse_all(test, swaps, COUNT(swaps), CHECKREPORT_BAD_LINE);
}

static void t_an_input_of_zeros_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30",
         "0000000000000000000000000000000000000000000000000000000000000000", 3},
    };
    refuse_all(test, swaps, COUNT(swaps), CHECKREPORT_BAD_LINE);
}

static void t_a_bad_find_or_example_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"door/entry.c:12 ", " ", 8}, {" r2 an", "  an", 8}, {" r2 an unknown ticket gets in", " r2 ", 8},
        {" r2 an unknown ticket gets in", " r2", 8}, {"gets in", "gets\x01in", 8}, {"gets in", "gets \xff", 8},
        {"gets in", "gets \xc2\x80in", 8}, {"gets in", "gets \xc2\x85in", 8}, {"gets in", "gets \xc2\x9fin", 8},
        {"X1 passed", "X1 good", 9},       {"X1 passed", "X1 passed ", 9},     {"X1 passed", "X1", 9},
        {"X1 passed", "X0 passed", 9},     {"X1 passed", "X01 passed", 9},     {"X1 passed", "X10000 passed", 9},
        {"X1 passed", "R1 passed", 9},     {"X1 passed", "X passed", 9},       {"X7 not run", "X7 not  run", 11},
    };
    refuse_all(test, swaps, COUNT(swaps), CHECKREPORT_BAD_LINE);
}

static void t_a_bad_rule_or_file_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"R1 checked r1_a", "R1 checked r1 a", 12}, {"R1 checked r1_a_ticket_goes_in_once", "R1 checked ", 12},
        {"R1 checked", "R1 looked", 12},
        {"R1 checked", "R0 checked", 12}, {"R1 checked", "X1 checked", 12}, {"R1 checked", "R10000 checked", 12},
        {" the list comes later", "", 13}, {" the list comes later", "   ", 13},
        {"R2 not checked", "R2 not looked", 13},
        {"R2 not checked", "R2 never checked", 13}, {FIRST_FILE " 48211", FIRST_FILE, 14},
        {FIRST_FILE " 48211", "48211", 14},
        {FIRST_FILE " 48211", FIRST_FILE " 048211", 14}, {FIRST_FILE " 48211", FIRST_FILE " 18446744073709551616", 14},
        {FIRST_FILE " 48211", FIRST_FILE "00 48211", 14}, {"list/phone-dark.png ", "", 14},
        {"list/phone-dark.png", "", 14}, {"phone-dark", "phone\x7f", 14},
    };
    refuse_all(test, swaps, COUNT(swaps), CHECKREPORT_BAD_LINE);
}

static void t_a_line_that_may_stand_once_is_refused_twice(ctest_t *test) {
    static const swap swaps[] = {
        {"tool ", "check examples\ntool ", 4}, {"tool ", "tool a\ntool ", 5}, {"finds 1", "expected 4\nfinds 1", 7},
        {"finds 1", "covered 4\nfinds 1", 7},
        {"find ", "finds 1\nfind ", 8},        {"example X2", "example X1", 10},   {"rule R2", "rule R1", 13},
        {"tool ", "input 1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\ntool ", 4},
    };
    refuse_all(test, swaps, COUNT(swaps), CHECKREPORT_TWICE);
}

static void t_a_missing_line_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"check examples\n", "", END_LINE - 1}, {"tool designtests 4 of today\n", "", END_LINE - 1},
        {"expected 4\n", "", END_LINE - 1},
        {"covered 4\n", "", END_LINE - 1},      {"finds 1\n", "", END_LINE - 1},
        {"input 1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\n", "", END_LINE - 1},
    };
    CHECK_EQ_U64(test, COUNT(swaps), SINGLES);
    refuse_all(test, swaps, COUNT(swaps), CHECKREPORT_MISSING);
}

static void t_a_contradiction_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"finds 1\n", "finds 0\n", 7},
        {"finds 1\n", "finds 2\n", 7},
        {"finds 1\nfind door/entry.c:12 r2 an unknown ticket gets in\n", "finds 0\n", 7},
        {"find ", "find door r1 a second one\nfind ", 7},
        {"covered 4\n", "covered 2\n", 6},
    };
    refuse_all(test, swaps, COUNT(swaps), CHECKREPORT_CONTRADICTION);
}

static core_str_t with_more(const char *start, const char *finish, uint32_t more) {
    core_str_t body = checkreportkit_body(whole());
    core_buf_truncate(&sample.into, body.len);
    for (uint32_t place = 0; place < more; place++) {
        core_buf_put_str(&sample.into, core_str_from_cstr(start));
        core_buf_put_u64(&sample.into, FIRST_NEW + place);
        core_buf_put_str(&sample.into, core_str_from_cstr(finish));
    }
    return checkreportkit_seal(&changed, core_buf_str(&sample.into));
}

static void too_many(ctest_t *test, const char *start, const char *finish, uint32_t more) {
    CHECK(test, checkreportkit_refused(with_more(start, finish, more), CHECKREPORT_TOO_MANY, END_LINE + more - 1u));
}

static void t_one_line_too_many_is_refused(ctest_t *test) {
    too_many(test, "find ", " r2 bad\n", CHECKREPORT_FIND_MAX);
    too_many(test, "example X", " passed\n", CHECKREPORT_EXAMPLE_MAX - 2);
    too_many(test, "rule R", " checked it\n", CHECKREPORT_RULE_MAX - 1);
    too_many(test, "file ", " " FIRST_FILE " 1\n", CHECKREPORT_FILE_MAX - 1);
}

static core_str_t with_end(const char *end) {
    core_str_t body = checkreportkit_body(whole());
    (void)core_buf_init(&changed.into, changed.bytes, sizeof changed.bytes);
    core_buf_put_str(&changed.into, body);
    core_buf_put_str(&changed.into, core_str_from_cstr(end));
    return core_buf_str(&changed.into);
}

static void t_a_wrong_end_is_refused(ctest_t *test) {
    CHECK(test, checkreportkit_refused(with_end("end " FIRST_FILE "\n"), CHECKREPORT_BAD_END, END_LINE));
    CHECK(test, checkreportkit_refused(with_end("end\n"), CHECKREPORT_BAD_LINE, END_LINE));
    CHECK(test, checkreportkit_refused(with_end("end " FIRST_FILE " \n"), CHECKREPORT_BAD_LINE, END_LINE));
    core_str_t written = checkreportkit_seal(&changed, checkreportkit_body(whole()));
    CHECK_EQ_U64(test, written.len, sample.into.len);
    core_buf_put_char(&changed.into, '\n');
    CHECK(test, checkreportkit_refused(core_buf_str(&changed.into), CHECKREPORT_AFTER_END, END_LINE + 1));
}

CTEST_SUITE("checkreport_refusal", {"the_first_line_is_the_version", t_the_first_line_is_the_version},
            {"an_unknown_word_is_refused", t_an_unknown_word_is_refused}, {"a_bad_head_is_refused", t_a_bad_head_is_refused},
            {"an_input_of_zeros_is_refused", t_an_input_of_zeros_is_refused},
            {"a_bad_find_or_example_is_refused", t_a_bad_find_or_example_is_refused},
            {"a_bad_rule_or_file_is_refused", t_a_bad_rule_or_file_is_refused},
            {"a_line_that_may_stand_once_is_refused_twice", t_a_line_that_may_stand_once_is_refused_twice},
            {"a_missing_line_is_refused", t_a_missing_line_is_refused}, {"a_contradiction_is_refused", t_a_contradiction_is_refused},
            {"one_line_too_many_is_refused", t_one_line_too_many_is_refused}, {"a_wrong_end_is_refused", t_a_wrong_end_is_refused})
