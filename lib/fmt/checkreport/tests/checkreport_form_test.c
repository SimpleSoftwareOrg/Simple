#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/checkreport/checkreport_readme.h"
#include "lib/fmt/checkreport/tests/checkreportkit.h"
#include "lib/fmt/designform/designform.h"

enum { PATH_BYTES = 41, FIRST_LISTED = 8, MANY_FINDS = 70000, BYTE_VALUES = 256 };

#define INPUT "1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30"
#define FIRST_FILE "3132333435363738393a3b3c3d3e3f404142434445464748494a4b4c4d4e4f50"
#define SECOND_FILE "5152535455565758595a5b5c5d5e5f606162636465666768696a6b6c6d6e6f70"
#define LONG_PATH "a/very/long/name/for/a/picture/of/a/page.png"

static checkreportkit_text text;
static checkreportkit_text again;
static checkreport report;
static checkreport seen;
static checkreport_refusal refusal;
static char marks[CHECKREPORT_FILE_MAX][PATH_BYTES + 1];

static const char fixed_body[] =
    "report 1\n"
    "check examples\n"
    "input " INPUT "\n"
    "tool designtests 4 of today\n"
    "expected 4\n"
    "covered 4\n"
    "finds 1\n"
    "find door/entry.c:12 r2 an unknown ticket gets in\n"
    "example X1 passed\n"
    "example X2 failed\n"
    "example X7 not run\n"
    "rule R1 checked r1_a_ticket_goes_in_once\n"
    "rule R2 not checked the list comes later\n"
    "file list/phone-dark.png " FIRST_FILE " 48211\n"
    "file list/phone-light.png " SECOND_FILE " 0\n";

static const char mixed_body[] =
    "report 1\n"
    "file list/phone-light.png " SECOND_FILE " 0\n"
    "rule R2 not checked the list comes later\n"
    "finds 1\n"
    "example X7 not run\n"
    "covered 4\n"
    "find door/entry.c:12 r2 an unknown ticket gets in\n"
    "tool designtests 4 of today\n"
    "example X1 passed\n"
    "check examples\n"
    "expected 4\n"
    "input " INPUT "\n";

static void t_the_text_is_fixed(ctest_t *test) {
    core_str_t written;
    checkreportkit_sample(&report);
    written = checkreportkit_write(&text, &report);
    CHECK_EQ_U64(test, written.len, sizeof fixed_body - 1u + CHECKREPORTKIT_END_BYTES);
    CHECK(test, core_str_eq(checkreportkit_body(written), core_str_from_cstr(fixed_body)));
    CHECK(test, core_str_eq(written, checkreportkit_seal(&again, core_str_from_cstr(fixed_body))));
}

static void there_and_back(ctest_t *test) {
    core_str_t written = checkreportkit_write(&text, &report);
    CHECK(test, written.len > 0u);
    memset(&seen, 1, sizeof seen);
    CHECK(test, checkreport_read(written, &seen, &refusal));
    CHECK_EQ_U64(test, refusal.reason, CHECKREPORT_FINE);
    CHECK_EQ_U64(test, refusal.line, 0);
    CHECK(test, seen.whole);
    CHECK_EQ_U64(test, seen.expected, report.expected);
    CHECK_EQ_U64(test, seen.covered, report.covered);
    CHECK_EQ_U64(test, seen.finds, report.finds);
    CHECK_EQ_U64(test, seen.find_count, report.find_count);
    CHECK_EQ_U64(test, seen.example_count, report.example_count);
    CHECK_EQ_U64(test, seen.rule_count, report.rule_count);
    CHECK_EQ_U64(test, seen.file_count, report.file_count);
    CHECK(test, core_str_eq(checkreportkit_write(&again, &seen), written));
}

static void check_the_head(ctest_t *test) {
    CHECK(test, core_str_eq(seen.check, report.check) && core_str_eq(seen.tool, report.tool));
    CHECK_EQ_MEM(test, seen.input, sizeof seen.input, report.input, sizeof report.input);
}

static void check_the_lists(ctest_t *test) {
    CHECK(test, core_str_eq(seen.find[0].place, report.find[0].place) && core_str_eq(seen.find[0].rule, report.find[0].rule));
    CHECK(test, core_str_eq(seen.find[0].text, report.find[0].text));
    CHECK_EQ_U64(test, seen.example[2].number, 7);
    CHECK_EQ_U64(test, seen.example[2].result, CHECKREPORT_EXAMPLE_NOT_RUN);
    CHECK(test, seen.rule[0].checked && core_str_eq(seen.rule[0].text, report.rule[0].text));
    CHECK(test, !seen.rule[1].checked && core_str_eq(seen.rule[1].text, report.rule[1].text));
    CHECK(test, core_str_eq(seen.file[0].path, report.file[0].path));
    CHECK_EQ_MEM(test, seen.file[0].hash, sizeof seen.file[0].hash, report.file[0].hash, sizeof report.file[0].hash);
    CHECK_EQ_U64(test, seen.file[0].bytes, report.file[0].bytes);
}

static void check_the_lines(ctest_t *test) {
    CHECK_EQ_U64(test, seen.find[0].line, FIRST_LISTED);
    CHECK_EQ_U64(test, seen.example[2].line, FIRST_LISTED + 3);
    CHECK_EQ_U64(test, seen.rule[1].line, FIRST_LISTED + 5);
    CHECK_EQ_U64(test, seen.file[1].line, FIRST_LISTED + 7);
}

static void fill_finds_and_files(void) {
    report.file_count = CHECKREPORT_FILE_MAX;
    for (uint32_t place = 0; place < CHECKREPORT_FILE_MAX; place++) {
        memset(marks[place], 'a', PATH_BYTES);
        marks[place][place % PATH_BYTES] = 'b';
        report.file[place] = (checkreport_file){.path = core_str_from_cstr(marks[place]), .bytes = UINT64_MAX - place};
        checkreportkit_hash(report.file[place].hash, place);
    }
    report.find_count = CHECKREPORT_FIND_MAX;
    for (uint32_t place = 0; place < CHECKREPORT_FIND_MAX; place++) {
        report.find[place] = (checkreport_find){core_str_from_cstr(marks[place]), core_str_from_cstr("r1"), core_str_from_cstr(" two  words "), 0};
    }
}

static void fill_examples_and_rules(void) {
    report.example_count = CHECKREPORT_EXAMPLE_MAX;
    for (uint32_t place = 0; place < CHECKREPORT_EXAMPLE_MAX; place++) {
        checkreport_result result = place % 2u == 0u ? CHECKREPORT_EXAMPLE_FAILED : CHECKREPORT_EXAMPLE_NOT_RUN;
        report.example[place] = (checkreport_example){CHECKREPORT_NUMBER_MAX - place, result, 0};
    }
    report.rule_count = CHECKREPORT_RULE_MAX;
    for (uint32_t place = 0; place < CHECKREPORT_RULE_MAX; place++) {
        report.rule[place] = (checkreport_rule){.text = core_str_from_cstr("because"), .number = CHECKREPORT_NUMBER_MAX - place, .checked = place % 2u == 0u};
    }
}

static void t_what_was_written_is_read_again(ctest_t *test) {
    checkreportkit_sample(&report);
    there_and_back(test);
    check_the_head(test);
    check_the_lists(test);
    check_the_lines(test);
    report.find_count = report.example_count = report.rule_count = report.file_count = report.finds = 0;
    report.expected = report.covered = 0;
    there_and_back(test);
}

static void t_every_list_may_be_full(ctest_t *test) {
    checkreportkit_sample(&report);
    fill_finds_and_files();
    fill_examples_and_rules();
    report.finds = CHECKREPORT_FIND_MAX;
    report.expected = report.covered = CHECKREPORT_EXAMPLE_MAX;
    there_and_back(test);
    CHECK_EQ_U64(test, seen.file[CHECKREPORT_FILE_MAX - 1].bytes, UINT64_MAX - (CHECKREPORT_FILE_MAX - 1));
    CHECK_EQ_U64(test, seen.example[0].number, CHECKREPORT_NUMBER_MAX);
    CHECK_EQ_U64(test, seen.rule[0].number, CHECKREPORT_NUMBER_MAX);
    report.finds = report.expected = report.covered = UINT32_MAX;
    there_and_back(test);
    CHECK_EQ_U64(test, checkreportkit_judge(&seen).answer, CHECKREPORT_FINDS);
}

static void t_the_longest_report_is_read(ctest_t *test) {
    static char filler[CHECKREPORT_BYTES + 1];
    size_t room;
    checkreportkit_sample(&report);
    report.find[0].text = core_str_from_cstr("a");
    room = CHECKREPORT_BYTES - checkreportkit_write(&text, &report).len;
    memset(filler, 'a', sizeof filler);
    report.find[0].text = (core_str_t){filler, room + 1u};
    there_and_back(test);
    CHECK_EQ_U64(test, checkreportkit_write(&text, &report).len, CHECKREPORT_BYTES);
    CHECK(test, core_buf_init(&again.into, again.bytes, sizeof again.bytes));
    core_buf_put_str(&again.into, core_buf_str(&text.into));
    core_buf_put_char(&again.into, 'a');
    CHECK(test, checkreportkit_refused(core_buf_str(&again.into), CHECKREPORT_TOO_LONG, 0));
    report.find[0].text.len++;
    CHECK(test, core_buf_init(&text.into, text.bytes, sizeof text.bytes));
    CHECK_EQ_U64(test, checkreport_write(&report, &text.into), CHECKREPORT_TOO_LONG);
    CHECK_EQ_U64(test, core_buf_len(&text.into), 0);
}

static void t_a_long_path_and_a_double_path_are_handed_on(ctest_t *test) {
    static const char *const paths[] = {LONG_PATH, LONG_PATH, "../out", "/etc/list", "a page.png", " b ", "\xc3\xa9.png",
                                        "\xc2\xa0\xc3\x9f.png", "\xe2\x80\xae.png", "half\xc3", "\xff", "\xc2\x85", " "};
    uint32_t count = sizeof paths / sizeof paths[0];
    CHECK(test, core_str_from_cstr(LONG_PATH).len > DESIGNFORM_PATH_BYTES);
    checkreportkit_sample(&report);
    report.file_count = count;
    for (uint32_t place = 0; place < count; place++) {
        report.file[place] = (checkreport_file){.path = core_str_from_cstr(paths[place]), .bytes = place};
        checkreportkit_hash(report.file[place].hash, place);
    }
    there_and_back(test);
    for (uint32_t place = 0; place < count; place++) {
        CHECK(test, core_str_eq(seen.file[place].path, core_str_from_cstr(paths[place])));
        CHECK_EQ_U64(test, seen.file[place].bytes, place);
        CHECK_EQ_U64(test, seen.file[place].hash[0], place);
        CHECK_EQ_U64(test, seen.file[place].line, FIRST_LISTED + 6u + place);
    }
}

static void t_a_path_may_hold_every_byte_but_a_line_break(ctest_t *test) {
    static char names[BYTE_VALUES][3];
    checkreportkit_sample(&report);
    report.file_count = 0;
    for (uint32_t byte = 0; byte < BYTE_VALUES; byte++) {
        if (byte == '\n') continue;
        memset(names[byte], 'a', sizeof names[byte]);
        memset(&names[byte][1], (int)byte, 1);
        report.file[report.file_count] = (checkreport_file){.path = {names[byte], sizeof names[byte]}, .bytes = byte};
        report.file_count++;
    }
    there_and_back(test);
    for (uint32_t place = 0; place < BYTE_VALUES - 1; place++) CHECK(test, core_str_eq(seen.file[place].path, report.file[place].path));
}

static void t_the_order_of_the_lines_has_no_meaning(ctest_t *test) {
    checkreportkit_sample(&report);
    CHECK(test, checkreport_read(checkreportkit_seal(&text, core_str_from_cstr(mixed_body)), &seen, &refusal));
    CHECK(test, core_str_eq(seen.check, report.check) && core_str_eq(seen.tool, report.tool));
    CHECK_EQ_U64(test, seen.expected, 4);
    CHECK_EQ_U64(test, seen.example[0].number, 7);
    CHECK_EQ_U64(test, seen.example[1].number, 1);
    CHECK_EQ_U64(test, seen.find[0].line, 7);
    CHECK_EQ_U64(test, checkreportkit_judge(&seen).answer, CHECKREPORT_FINDS);
}

static void t_the_example_of_the_readme_is_a_report(ctest_t *test) {
    core_str_t rest = {(const char *)checkreport_readme, checkreport_readme_len};
    core_str_t body = {NULL, 0};
    CHECK(test, core_str_split_once(rest, core_str_from_cstr("## Example\n\n```\n"), NULL, &rest));
    CHECK(test, core_str_split_once(rest, core_str_from_cstr("end HASH\n```\n"), &body, NULL));
    CHECK(test, checkreport_read(checkreportkit_seal(&text, body), &seen, &refusal));
    CHECK_EQ_U64(test, checkreport_judge(&seen, core_str_from_cstr("examples"), seen.input).answer, CHECKREPORT_FINDS);
    CHECK(test, core_str_eq(checkreportkit_body(checkreportkit_write(&again, &seen)), body));
}

static void t_more_finds_than_lines_fit(ctest_t *test) {
    checkreportkit_sample(&report);
    fill_finds_and_files();
    report.finds = MANY_FINDS;
    there_and_back(test);
}

static void t_a_whole_design_fits(ctest_t *test) {
    CHECK_EQ_U64(test, CHECKREPORT_EXAMPLE_MAX, DESIGNFORM_EXAMPLES);
    CHECK_EQ_U64(test, CHECKREPORT_RULE_MAX, DESIGNFORM_RULES);
    CHECK_EQ_U64(test, CHECKREPORT_FILE_MAX, DESIGNFORM_FILES);
}

CTEST_SUITE("checkreport_form", {"the_text_is_fixed", t_the_text_is_fixed},
            {"what_was_written_is_read_again", t_what_was_written_is_read_again}, {"every_list_may_be_full", t_every_list_may_be_full},
            {"the_longest_report_is_read", t_the_longest_report_is_read},
            {"a_long_path_and_a_double_path_are_handed_on", t_a_long_path_and_a_double_path_are_handed_on},
            {"a_path_may_hold_every_byte_but_a_line_break", t_a_path_may_hold_every_byte_but_a_line_break},
            {"the_order_of_the_lines_has_no_meaning", t_the_order_of_the_lines_has_no_meaning},
            {"the_example_of_the_readme_is_a_report", t_the_example_of_the_readme_is_a_report},
            {"more_finds_than_lines_fit", t_more_finds_than_lines_fit}, {"a_whole_design_fits", t_a_whole_design_fits})
