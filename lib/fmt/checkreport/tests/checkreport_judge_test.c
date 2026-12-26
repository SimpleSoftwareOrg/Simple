#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/checkreport/tests/checkreportkit.h"

static checkreportkit_text text;
static checkreportkit_text changed;
static checkreport report;
static checkreport seen;
static checkreport_refusal refusal;

static void clean_sample(void) {
    checkreportkit_sample(&report);
    report.finds = report.find_count = 0;
    report.example[1].result = CHECKREPORT_EXAMPLE_PASSED;
}

static checkreport_judgement judged(ctest_t *test) {
    CHECK(test, checkreport_read(checkreportkit_write(&text, &report), &seen, &refusal));
    return checkreportkit_judge(&seen);
}

static void expect(ctest_t *test, checkreport_answer answer, checkreport_silence why) {
    checkreport_judgement judgement = judged(test);
    CHECK_EQ_U64(test, judgement.answer, answer);
    CHECK_EQ_U64(test, judgement.why, why);
}

static void t_all_covered_and_no_find_has_passed(ctest_t *test) {
    clean_sample();
    expect(test, CHECKREPORT_PASSED, CHECKREPORT_NOT_SILENT);
}

static void t_a_report_without_an_end_did_not_say(ctest_t *test) {
    core_str_t written;
    uint32_t line = 1;
    clean_sample();
    written = checkreportkit_write(&text, &report);
    CHECK(test, checkreportkit_refused((core_str_t){written.ptr, 0}, CHECKREPORT_NO_TEXT, 0));
    CHECK(test, checkreportkit_refused((core_str_t){NULL, 0}, CHECKREPORT_NO_TEXT, 0));
    for (size_t length = 1; length < written.len; length++) {
        line += written.ptr[length - 1u] == '\n' ? 1u : 0u;
        CHECK(test, checkreportkit_refused((core_str_t){written.ptr, length}, CHECKREPORT_CUT, line));
    }
    CHECK_EQ_U64(test, line, 15);
}

static void t_a_changed_byte_did_not_say(ctest_t *test) {
    core_str_t written;
    clean_sample();
    written = checkreportkit_write(&text, &report);
    for (size_t place = 0; place < written.len; place++) {
        char before = text.bytes[place];
        text.bytes[place] = before == '1' ? '2' : '1';
        CHECK(test, !checkreport_read(written, &seen, &refusal));
        CHECK_EQ_U64(test, checkreportkit_judge(&seen).answer, CHECKREPORT_DID_NOT_SAY);
        text.bytes[place] = before;
    }
    CHECK(test, checkreport_read(written, &seen, &refusal));
}

static void t_less_covered_than_expected_did_not_say(ctest_t *test) {
    clean_sample();
    report.expected = report.covered + 1u;
    expect(test, CHECKREPORT_DID_NOT_SAY, CHECKREPORT_NOT_COVERED);
    report.expected = report.covered - 1u;
    expect(test, CHECKREPORT_DID_NOT_SAY, CHECKREPORT_NOT_COVERED);
}

static void t_nothing_expected_did_not_say(ctest_t *test) {
    clean_sample();
    report.example_count = report.expected = report.covered = 0;
    expect(test, CHECKREPORT_DID_NOT_SAY, CHECKREPORT_NOTHING_EXPECTED);
}

static void t_a_report_about_another_input_did_not_say(ctest_t *test) {
    clean_sample();
    report.input[CHECKREPORT_HASH_BYTES - 1] ^= 1u;
    expect(test, CHECKREPORT_DID_NOT_SAY, CHECKREPORT_OTHER_INPUT);
    checkreportkit_sample(&report);
    report.input[0] ^= 1u;
    expect(test, CHECKREPORT_DID_NOT_SAY, CHECKREPORT_OTHER_INPUT);
}

static void t_a_report_of_another_check_did_not_say(ctest_t *test) {
    clean_sample();
    report.check = core_str_from_cstr("example");
    expect(test, CHECKREPORT_DID_NOT_SAY, CHECKREPORT_OTHER_CHECK);
    checkreportkit_sample(&report);
    report.check = core_str_from_cstr("rules");
    expect(test, CHECKREPORT_DID_NOT_SAY, CHECKREPORT_OTHER_CHECK);
}

static void t_an_unknown_line_did_not_say(ctest_t *test) {
    clean_sample();
    core_str_t written = checkreportkit_write(&text, &report);
    CHECK(test, checkreportkit_refused(checkreportkit_with(&changed, written, "example X1", "picture 1"), CHECKREPORT_UNKNOWN_WORD, 8));
    CHECK(test, checkreportkit_refused(checkreportkit_with(&changed, written, "report 1\n", "report 2\n"), CHECKREPORT_BAD_VERSION, 1));
}

static void t_a_find_is_a_find(ctest_t *test) {
    checkreportkit_sample(&report);
    expect(test, CHECKREPORT_FINDS, CHECKREPORT_NOT_SILENT);
    report.expected = report.covered + 1u;
    expect(test, CHECKREPORT_FINDS, CHECKREPORT_NOT_SILENT);
}

static void t_not_run_is_covered_and_counted_apart(ctest_t *test) {
    checkreport_judgement judgement;
    clean_sample();
    judgement = judged(test);
    CHECK_EQ_U64(test, judgement.answer, CHECKREPORT_PASSED);
    CHECK_EQ_U64(test, judgement.not_run, 1);
    CHECK_EQ_U64(test, judgement.not_checked, 1);
    report.example[0].result = CHECKREPORT_EXAMPLE_NOT_RUN;
    judgement = judged(test);
    CHECK_EQ_U64(test, judgement.answer, CHECKREPORT_PASSED);
    CHECK_EQ_U64(test, judgement.not_run, 2);
    CHECK_EQ_U64(test, judgement.not_checked, 1);
}

static void t_an_example_without_a_line_did_not_say(ctest_t *test) {
    clean_sample();
    report.expected = report.covered = report.example_count;
    expect(test, CHECKREPORT_PASSED, CHECKREPORT_NOT_SILENT);
    report.example_count--;
    report.covered = report.example_count;
    expect(test, CHECKREPORT_DID_NOT_SAY, CHECKREPORT_NOT_COVERED);
}

static void t_a_report_that_was_not_read_did_not_say(ctest_t *test) {
    clean_sample();
    CHECK_EQ_U64(test, checkreportkit_judge(&report).answer, CHECKREPORT_DID_NOT_SAY);
    CHECK_EQ_U64(test, checkreportkit_judge(&report).why, CHECKREPORT_NOT_READ);
}

CTEST_SUITE("checkreport_judge", {"all_covered_and_no_find_has_passed", t_all_covered_and_no_find_has_passed},
            {"a_report_without_an_end_did_not_say", t_a_report_without_an_end_did_not_say},
            {"a_changed_byte_did_not_say", t_a_changed_byte_did_not_say},
            {"less_covered_than_expected_did_not_say", t_less_covered_than_expected_did_not_say},
            {"nothing_expected_did_not_say", t_nothing_expected_did_not_say},
            {"a_report_about_another_input_did_not_say", t_a_report_about_another_input_did_not_say},
            {"a_report_of_another_check_did_not_say", t_a_report_of_another_check_did_not_say},
            {"an_unknown_line_did_not_say", t_an_unknown_line_did_not_say}, {"a_find_is_a_find", t_a_find_is_a_find},
            {"not_run_is_covered_and_counted_apart", t_not_run_is_covered_and_counted_apart},
            {"an_example_without_a_line_did_not_say", t_an_example_without_a_line_did_not_say},
            {"a_report_that_was_not_read_did_not_say", t_a_report_that_was_not_read_did_not_say})
