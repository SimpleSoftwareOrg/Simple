#include <string.h>

#include "ctest/ctest.h"
#include "tools/design/step/tests/designstep_kit.h"

static char long_bad_line[260];
static char blank_lines[220];

static void t_a_tool_that_dies_has_not_checked(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(agreed, "rule R1 checked r1_enters_once\nrule R2 checked r2_unknown_refused\n");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, (core_str_t){"", 0u}), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 2u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 0u);
    checkreport_judgement judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("examples"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_DID_NOT_SAY);
    CHECK_EQ_U64(test, (uint64_t)judge.why, (uint64_t)CHECKREPORT_NOT_COVERED);
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, core_str_from_cstr("X1 passed\nX2 pa")), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 2u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 1u);
    CHECK_EQ_U64(test, designstep_kit_report.finds, 1u);
    CHECK(test, designstep_kit_has_place_find("examples.txt:2", "bad_line"));
    judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("examples"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_FINDS);
}

static void t_a_missing_example_is_not_covered(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(agreed, "rule R1 checked r1_enters_once\nrule R2 checked r2_unknown_refused\n");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, core_str_from_cstr("X1 passed\n")), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 2u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 1u);
    CHECK_EQ_U64(test, designstep_kit_report.finds, 0u);
    checkreport_judgement judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("examples"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_DID_NOT_SAY);
    CHECK_EQ_U64(test, (uint64_t)judge.why, (uint64_t)CHECKREPORT_NOT_COVERED);
}

static void t_failed_not_run_and_bad_lines_are_handled(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(agreed, "rule R1 checked r1_enters_once\nrule R2 checked r2_unknown_refused\n");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, core_str_from_cstr("X1 passed\nX2 not run\n")), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 2u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 2u);
    CHECK_EQ_U64(test, designstep_kit_report.finds, 0u);
    checkreport_judgement judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("examples"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_PASSED);
    CHECK_EQ_U64(test, judge.not_run, 1u);
    core_str_t mixed = core_str_from_cstr("X1 failed\nX1 passed\nX9 passed\n\nX02 passed\nX2 passed \nX2 maybe\n");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, mixed), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.covered, 1u);
    CHECK_EQ_U64(test, designstep_kit_report.finds, 7u);
    CHECK(test, designstep_kit_has_place_find("examples.txt:1", "example_failed"));
    CHECK(test, designstep_kit_has_place_find("examples.txt:2", "example_twice"));
    CHECK(test, designstep_kit_has_place_find("examples.txt:3", "unknown_example"));
    CHECK(test, designstep_kit_has_place_find("examples.txt:4", "bad_line"));
    CHECK(test, designstep_kit_has_place_find("examples.txt:5", "bad_line"));
    CHECK(test, designstep_kit_has_place_find("examples.txt:6", "bad_line"));
    CHECK(test, designstep_kit_has_place_find("examples.txt:7", "bad_line"));
}

static void t_a_good_line_without_its_end_is_not_covered(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(agreed, "");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, core_str_from_cstr("X2 passed\nX1 passed")), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.covered, 1u);
    CHECK_EQ_U64(test, designstep_kit_report.finds, 1u);
    CHECK(test, designstep_kit_has_place_find("examples.txt:2", "bad_line"));
}

static void t_result_rules_are_copied_into_examples_report(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result_hash(
        "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
        "rule R1 checked r1_enters_once\nrule R2 not checked later\n");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, core_str_from_cstr("X1 passed\nX2 passed\n")), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.rule_count, 2u);
    CHECK(test, designstep_kit_report.rule[0].checked);
    CHECK(test, !designstep_kit_report.rule[1].checked);
    CHECK(test, designstep_kit_has_find("wrong_from", "from hash does not match agreed.design"));
}

static void t_nothing_to_check_has_not_passed(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_no_rules();
    core_str_t result = designstep_kit_make_result(agreed, "");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, (core_str_t){"", 0u}), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 0u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 0u);
    checkreport_judgement judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("examples"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_DID_NOT_SAY);
    CHECK_EQ_U64(test, (uint64_t)judge.why, (uint64_t)CHECKREPORT_NOTHING_EXPECTED);
}

static void check_zero_examples_find(ctest_t *test, core_str_t result, core_str_t examples) {
    core_str_t agreed = designstep_kit_agreed_no_rules();
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, examples), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 0u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 0u);
    CHECK_EQ_U64(test, designstep_kit_report.finds, 1u);
    checkreport_judgement judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("examples"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_FINDS);
    CHECK_EQ_U64(test, (uint64_t)judge.why, (uint64_t)CHECKREPORT_NOT_SILENT);
}

static void t_zero_examples_with_find_reports_finds(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_no_rules();
    core_str_t good_res = designstep_kit_make_result(agreed, "");
    check_zero_examples_find(test, good_res, core_str_from_cstr("junk\n"));
    check_zero_examples_find(test, good_res, core_str_from_cstr("X1 passed\n"));
    core_str_t wrong_res = designstep_kit_make_result_hash(
        "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd", "");
    check_zero_examples_find(test, wrong_res, (core_str_t){"", 0u});
}

static void t_bad_text_is_cut_and_sanitized(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(agreed, "rule R1 checked r1_enters_once\nrule R2 checked r2_unknown_refused\n");
    memset(long_bad_line, 'a', 199u);
    long_bad_line[199] = (char)0xc3u;
    long_bad_line[200] = (char)0xa9u;
    memset(long_bad_line + 201u, 'b', 40u);
    long_bad_line[241] = '\x07';
    long_bad_line[242] = '\n';
    long_bad_line[243] = '\x01';
    long_bad_line[244] = '\x7f';
    long_bad_line[245] = (char)0xc2u;
    long_bad_line[246] = (char)0x85u;
    long_bad_line[247] = (char)0xffu;
    long_bad_line[248] = '\n';
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, (core_str_t){long_bad_line, 249u}), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.finds, 2u);
    CHECK_EQ_U64(test, designstep_kit_report.find[0].text.len, 199u);
    CHECK(test, core_str_eq(designstep_kit_report.find[1].text, core_str_from_cstr("empty or control line")));
}

static void t_blank_and_space_padded_find_text_uses_fallback(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(agreed, "rule R1 checked r1_enters_once\nrule R2 checked r2_unknown_refused\n");
    static const char prefix[12] = {'\n', ' ', ' ', ' ', '\n', '\0', '\n', (char)0xc2u, (char)0x85u, '\n', (char)0xffu, '\n'};
    memcpy(blank_lines, prefix, sizeof prefix);
    memset(blank_lines + sizeof prefix, ' ', 200u);
    blank_lines[sizeof prefix + 200u] = 'x';
    blank_lines[sizeof prefix + 201u] = '\n';
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, (core_str_t){blank_lines, sizeof prefix + 202u}), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.finds, 6u);
    CHECK(test, core_str_eq(designstep_kit_report.find[0].text, core_str_from_cstr("empty line")));
    for (uint32_t index = 1u; index < 6u; index++) {
        CHECK(test, core_str_eq(designstep_kit_report.find[index].text, core_str_from_cstr("empty or control line")));
    }
}

CTEST_SUITE("designstep_examples",
            {"a_tool_that_dies_has_not_checked", t_a_tool_that_dies_has_not_checked},
            {"a_missing_example_is_not_covered", t_a_missing_example_is_not_covered},
            {"failed_not_run_and_bad_lines_are_handled", t_failed_not_run_and_bad_lines_are_handled},
            {"a_good_line_without_its_end_is_not_covered", t_a_good_line_without_its_end_is_not_covered},
            {"result_rules_are_copied_into_examples_report", t_result_rules_are_copied_into_examples_report},
            {"nothing_to_check_has_not_passed", t_nothing_to_check_has_not_passed},
            {"zero_examples_with_find_reports_finds", t_zero_examples_with_find_reports_finds},
            {"bad_text_is_cut_and_sanitized", t_bad_text_is_cut_and_sanitized},
            {"blank_and_space_padded_find_text_uses_fallback", t_blank_and_space_padded_find_text_uses_fallback})
