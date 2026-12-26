#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/checkreport/tests/checkreportkit.h"

#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

static checkreportkit_text text;
static checkreport report;
static char small[CHECKREPORTKIT_ROOM];

static void refused(ctest_t *test, checkreport_reason wanted) {
    CHECK(test, core_buf_init(&text.into, text.bytes, sizeof text.bytes));
    core_buf_put_str(&text.into, core_str_from_cstr("before"));
    CHECK_EQ_U64(test, checkreport_write(&report, &text.into), wanted);
    CHECK_EQ_STR(test, core_buf_cstr(&text.into), "before");
    checkreportkit_sample(&report);
}

static void t_a_buffer_that_is_too_small_stays_as_it_was(ctest_t *test) {
    core_buf_t into;
    size_t needed;
    checkreportkit_sample(&report);
    needed = sizeof "before" + checkreportkit_write(&text, &report).len;
    for (size_t less = 0; less <= CHECKREPORTKIT_END_BYTES + 1u; less++) {
        CHECK(test, core_buf_init(&into, small, needed - less));
        core_buf_put_str(&into, core_str_from_cstr("before"));
        CHECK_EQ_U64(test, checkreport_write(&report, &into), less == 0u ? CHECKREPORT_FINE : CHECKREPORT_NO_ROOM);
        CHECK_EQ_U64(test, core_buf_len(&into), less == 0u ? needed - 1u : sizeof "before" - 1u);
        CHECK(test, !core_buf_overflow(&into));
        CHECK_EQ_U64(test, small[core_buf_len(&into)], 0);
    }
}

static void t_a_report_behind_other_text_is_the_same(ctest_t *test) {
    core_buf_t into;
    checkreportkit_sample(&report);
    core_str_t alone = checkreportkit_write(&text, &report);
    CHECK(test, core_buf_init(&into, small, sizeof small));
    core_buf_put_str(&into, core_str_from_cstr("before"));
    CHECK_EQ_U64(test, checkreport_write(&report, &into), CHECKREPORT_FINE);
    CHECK_EQ_STR(test, core_buf_cstr(&into) + sizeof "before" - 1u, alone.ptr);
}

static void t_a_part_that_no_reader_takes_is_not_written(ctest_t *test) {
    static const char *const no_word[] = {"", "two words", "line\nbreak", "\x7f", "\xc2\x85", "\xc3"};
    static const char *const no_text[] = {"", "  ", "line\nbreak", "tab\there", "\x7f", "next\xc2\x85line", "half \xc3"};
    checkreportkit_sample(&report);
    for (size_t place = 0; place < COUNT(no_word); place++) {
        core_str_t bad = core_str_from_cstr(no_word[place]);
        report.check = bad;
        refused(test, CHECKREPORT_BAD_LINE);
        report.find[0].place = bad;
        refused(test, CHECKREPORT_BAD_LINE);
        report.find[0].rule = bad;
        refused(test, CHECKREPORT_BAD_LINE);
        report.rule[0].text = bad;
        refused(test, CHECKREPORT_BAD_LINE);
    }
    for (size_t place = 0; place < COUNT(no_text); place++) {
        core_str_t bad = core_str_from_cstr(no_text[place]);
        report.tool = bad;
        refused(test, CHECKREPORT_BAD_LINE);
        report.find[0].text = bad;
        refused(test, CHECKREPORT_BAD_LINE);
        report.rule[1].text = bad;
        refused(test, CHECKREPORT_BAD_LINE);
    }
}

static void t_half_a_letter_at_the_end_of_the_memory_is_not_written(ctest_t *test) {
    static const char half[] = {'a', '\xc2'};
    const core_str_t bad = {half, sizeof half};
    checkreportkit_sample(&report);
    report.check = bad;
    refused(test, CHECKREPORT_BAD_LINE);
    report.tool = bad;
    refused(test, CHECKREPORT_BAD_LINE);
}

static void t_a_path_that_no_line_can_hold_is_not_written(ctest_t *test) {
    static const char *const no_path[] = {"", "\n", "line\nbreak", "end\n"};
    checkreportkit_sample(&report);
    for (size_t place = 0; place < COUNT(no_path); place++) {
        report.file[1].path = core_str_from_cstr(no_path[place]);
        refused(test, CHECKREPORT_BAD_LINE);
    }
}

static void t_a_number_out_of_range_is_not_written(ctest_t *test) {
    static const uint32_t numbers[] = {0, CHECKREPORT_NUMBER_MAX + 1};
    checkreportkit_sample(&report);
    for (size_t place = 0; place < COUNT(numbers); place++) {
        report.example[2].number = numbers[place];
        refused(test, CHECKREPORT_BAD_LINE);
        report.rule[1].number = numbers[place];
        refused(test, CHECKREPORT_BAD_LINE);
    }
    report.example[0].result = 0;
    refused(test, CHECKREPORT_BAD_LINE);
    report.example[0].result = CHECKREPORT_EXAMPLE_NOT_RUN + 1;
    refused(test, CHECKREPORT_BAD_LINE);
    report.protected_by = CHECKREPORT_PROTECTED_JUDGE + 1;
    refused(test, CHECKREPORT_BAD_LINE);
    memset(report.input, 0, sizeof report.input);
    refused(test, CHECKREPORT_BAD_LINE);
}

static void t_too_many_and_twice_are_not_written(ctest_t *test) {
    checkreportkit_sample(&report);
    report.find_count = CHECKREPORT_FIND_MAX + 1;
    refused(test, CHECKREPORT_TOO_MANY);
    report.example_count = CHECKREPORT_EXAMPLE_MAX + 1;
    refused(test, CHECKREPORT_TOO_MANY);
    report.rule_count = CHECKREPORT_RULE_MAX + 1;
    refused(test, CHECKREPORT_TOO_MANY);
    report.file_count = CHECKREPORT_FILE_MAX + 1;
    refused(test, CHECKREPORT_TOO_MANY);
    report.example[2].number = report.example[0].number;
    refused(test, CHECKREPORT_TWICE);
    report.rule[1].number = report.rule[0].number;
    refused(test, CHECKREPORT_TWICE);
}

static void t_a_contradiction_is_not_written(ctest_t *test) {
    checkreportkit_sample(&report);
    report.finds = 2;
    refused(test, CHECKREPORT_CONTRADICTION);
    report.finds = report.find_count = 0;
    refused(test, CHECKREPORT_CONTRADICTION);
    report.covered = 2;
    refused(test, CHECKREPORT_CONTRADICTION);
}

CTEST_SUITE("checkreport_write", {"a_buffer_that_is_too_small_stays_as_it_was", t_a_buffer_that_is_too_small_stays_as_it_was},
            {"a_report_behind_other_text_is_the_same", t_a_report_behind_other_text_is_the_same},
            {"a_part_that_no_reader_takes_is_not_written", t_a_part_that_no_reader_takes_is_not_written},
            {"half_a_letter_at_the_end_of_the_memory_is_not_written", t_half_a_letter_at_the_end_of_the_memory_is_not_written},
            {"a_path_that_no_line_can_hold_is_not_written", t_a_path_that_no_line_can_hold_is_not_written},
            {"a_number_out_of_range_is_not_written", t_a_number_out_of_range_is_not_written},
            {"too_many_and_twice_are_not_written", t_too_many_and_twice_are_not_written},
            {"a_contradiction_is_not_written", t_a_contradiction_is_not_written})
