#include "ctest/ctest.h"
#include "tools/design/step/tests/designstep_kit.h"

static void t_each_check_gives_a_whole_report(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t good_res = designstep_kit_make_result(agreed, "rule R1 checked r1_enters_once\nrule R2 checked r2_unknown_refused\n");
    core_str_t encoded;
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, agreed, good_res, (core_str_t){"", 0u}), 0);
    CHECK(test, designstep_kit_encode_and_read(&encoded));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 3u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 3u);
    CHECK_EQ_U64(test, designstep_kit_report.finds, 0u);
    CHECK_EQ_U64(test, (uint64_t)designstep_kit_report.protected_by, (uint64_t)CHECKREPORT_PROTECTED_NOT_SAID);
    CHECK(test, core_str_find(encoded, core_str_from_cstr("\nprotected ")) == CORE_NPOS);
    checkreport_judgement judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("rules"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_PASSED);
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, good_res, core_str_from_cstr("X1 passed\nX2 passed\n")), 0);
    CHECK(test, designstep_kit_encode_and_read(&encoded));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 2u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 2u);
    judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("examples"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_PASSED);
    core_str_t analysis = designstep_kit_agreed_analysis();
    core_str_t ana_res = designstep_kit_make_result(analysis, "rule R1 checked r1_rejects_repeat\n");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, analysis, ana_res, (core_str_t){"", 0u}), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("rules"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_PASSED);
}

static void t_r22_a_rule_without_a_row_is_a_finding(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(agreed, "rule R1 checked r1_enters_once\nrule R9 checked r9_extra\n");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, agreed, result, (core_str_t){"", 0u}), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 3u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 2u);
    CHECK_EQ_U64(test, designstep_kit_report.finds, 2u);
    CHECK(test, designstep_kit_has_find("missing_rule", "R2: An unknown ticket is refused."));
    CHECK(test, designstep_kit_has_find("unknown_rule", "R9 is not in agreed.design"));
    CHECK_EQ_U64(test, designstep_kit_report.rule_count, 1u);
    checkreport_judgement judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("rules"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_FINDS);
}

static void t_not_checked_with_a_reason_passes_and_is_in_the_report(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(
        agreed, "rule R1 checked r1_enters_once\nrule R2 not checked ticket list arrives later\n");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, agreed, result, (core_str_t){"", 0u}), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 3u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 3u);
    CHECK_EQ_U64(test, designstep_kit_report.finds, 0u);
    CHECK_EQ_U64(test, designstep_kit_report.rule_count, 2u);
    CHECK(test, !designstep_kit_report.rule[1].checked);
    CHECK(test, core_str_eq(designstep_kit_report.rule[1].text, core_str_from_cstr("ticket list arrives later")));
    checkreport_judgement judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("rules"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_PASSED);
    CHECK_EQ_U64(test, judge.not_checked, 1u);
}

static void t_not_checked_without_reason_is_refused(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(agreed, "rule R1 checked r1_enters_once\nrule R2 not checked\n");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, agreed, result, (core_str_t){"", 0u}), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.place, "result.design");
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "no_text");
}

static void t_result_for_another_design_is_a_finding(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result_hash(
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
        "rule R1 checked r1_enters_once\nrule R2 checked r2_unknown_refused\n");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, agreed, result, (core_str_t){"", 0u}), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.finds, 1u);
    CHECK(test, designstep_kit_has_find("wrong_from", "from hash does not match agreed.design"));
    checkreport_judgement judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("rules"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_FINDS);
}

static void t_empty_rules_design_has_expected_one(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_no_rules();
    core_str_t result = designstep_kit_make_result(agreed, "");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, agreed, result, (core_str_t){"", 0u}), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 1u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 1u);
    CHECK_EQ_U64(test, designstep_kit_report.finds, 0u);
    checkreport_judgement judge = checkreport_judge(&designstep_kit_report, core_str_from_cstr("rules"), designstep_kit_state.report.input);
    CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_PASSED);
}

CTEST_SUITE("designstep_rules",
            {"each_check_gives_a_whole_report", t_each_check_gives_a_whole_report},
            {"r22_a_rule_without_a_row_is_a_finding", t_r22_a_rule_without_a_row_is_a_finding},
            {"not_checked_with_a_reason_passes_and_is_in_the_report", t_not_checked_with_a_reason_passes_and_is_in_the_report},
            {"not_checked_without_reason_is_refused", t_not_checked_without_reason_is_refused},
            {"result_for_another_design_is_a_finding", t_result_for_another_design_is_a_finding},
            {"empty_rules_design_has_expected_one", t_empty_rules_design_has_expected_one})
