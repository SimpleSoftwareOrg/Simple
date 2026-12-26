#include "ctest/ctest.h"
#include "lib/sim/itemsim/tests/itemsim_kit.h"

#include <stdio.h>
#include <string.h>

static itemsim_rule_status rule_rows[ITEMSIM_RULES];
static itemsim_case all_cases[ITEMSIM_CASES];

static const itemsim_fact r9_ask = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 10, .item = 1, .ask = 1,
    .ask_kind = ASKBOOK_LOOK_AT_MOCKUPS, .flag_first = true,
    .person = ITEMSIM_PERSON_ASKER, .paper = 1, .value = 1440};
static const itemsim_fact r9_early = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 1449, .item = 1,
    .step = 10, .role = 3, .place = 1, .stage = STAGETABLE_BUILD};
static const itemsim_fact r9_after = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 1450, .item = 1,
    .step = 10, .role = 3, .place = 1, .stage = STAGETABLE_BUILD};
static const itemsim_fact silent_ask = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 1, .item = 1, .ask = 1,
    .ask_kind = ASKBOOK_CONFIRM_EXAMPLES, .flag_first = true,
    .person = ITEMSIM_PERSON_ASKER, .paper = 1, .value = 1440};
static const itemsim_fact silent_settle = {
    .kind = ITEMSIM_FACT_ASK_SETTLED, .minute = 1441, .item = 1, .ask = 1};
static const itemsim_fact silent_rel = {
    .kind = ITEMSIM_FACT_RELEASE_ORDERED, .minute = 1450, .item = 1};

static const itemsim_fact r9_repair_early = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 11, .item = 1,
    .step = 11, .role = 3, .place = 1, .stage = STAGETABLE_REPAIR};
static const itemsim_fact r9_no_ask = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 1440, .item = 2,
    .step = 12, .role = 3, .place = 1, .stage = STAGETABLE_BUILD};

static void t_r9_no_screen_is_built_before_a_look_or_a_day(ctest_t *test) {
    CHECK_EQ_U64(test, itemsim_check_screen_start(true, false, 10, 1449), ITEMSIM_E_EARLY_SCREEN);
    CHECK_EQ_U64(test, itemsim_check_screen_start(true, false, 10, 1450), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_check_screen_start(true, true, 10, 11), ITEMSIM_OK);
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 20, STAGETABLE_FULL, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_critics(1, 5), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_ask), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_early), ITEMSIM_E_EARLY_SCREEN);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_repair_early), ITEMSIM_E_EARLY_SCREEN);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_after), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_open_item(2, 22, STAGETABLE_FULL, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_no_ask), ITEMSIM_E_EARLY_SCREEN);
}

static void t_the_examples_of_a_silent_person_stay_not_confirmed(ctest_t *test) {
    const itemsim_item_meta *meta;
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 21, STAGETABLE_FULL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&silent_ask), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&silent_settle), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&silent_rel), ITEMSIM_OK);
    meta = &itemsim_kit_runner.state.meta[0];
    CHECK(test, meta->examples_silent && !meta->examples_confirmed);
}

static void t_all_twenty_three_rules_covered_and_missing_reported(ctest_t *test) {
    size_t total = itemsim_case_count();
    uint32_t covered;
    uint32_t number = 1u;
    itemsim_case empty_list[1] = {{0}};
    CHECK_EQ_U64(test, total, ITEMSIM_CASES);
    for (size_t index = 0; index < total; index++) {
        all_cases[index] = *itemsim_case_of(number);
        number = number + 1u;
    }
    covered = itemsim_rule_coverage(all_cases, total, rule_rows);
    CHECK_EQ_U64(test, covered, ITEMSIM_RULES);
    for (uint32_t index = 0; index < ITEMSIM_RULES; index++) CHECK(test, rule_rows[index].checked);
    covered = itemsim_rule_coverage(empty_list, 1, rule_rows);
    CHECK_EQ_U64(test, covered, 0);
    for (uint32_t index = 0; index < ITEMSIM_RULES; index++) {
        printf("R%u: %s\n", rule_rows[index].rule, rule_rows[index].label);
        CHECK_EQ_U64(test, (uint64_t)strcmp(rule_rows[index].label, "not checked"), 0);
    }
}

static void t_r22_rule_gate_refuses_gap(ctest_t *test) {
    itemsim_fact gap = {.kind = ITEMSIM_FACT_PAPER_CHECKED, .minute = 1, .item = 1,
                        .flag_first = true, .stage_answer = STAGETABLE_DONE,
                        .value = 2, .extra = 1, .tokens = 0};
    CHECK_EQ_U64(test, itemsim_check_rule_gate(2, 1, 0), ITEMSIM_E_RULE_UNCHECKED);
    CHECK_EQ_U64(test, itemsim_check_rule_gate(2, 1, 1), ITEMSIM_OK);
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 23, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&gap), ITEMSIM_E_RULE_UNCHECKED);
}

static const itemsim_fact r9_mock_one = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 1, .item = 1, .ask = 1,
    .ask_kind = ASKBOOK_LOOK_AT_MOCKUPS, .flag_first = true,
    .person = ITEMSIM_PERSON_ASKER, .paper = 1, .value = 1440};
static const itemsim_fact r9_mock_yes = {
    .kind = ITEMSIM_FACT_ASK_ANSWERED, .minute = 2, .item = 1, .ask = 1,
    .ask_answer = ASKBOOK_YES, .person = ITEMSIM_PERSON_ASKER};
static const itemsim_fact r9_mock_two = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 10, .item = 1, .ask = 2,
    .ask_kind = ASKBOOK_LOOK_AT_MOCKUPS, .flag_first = true,
    .person = ITEMSIM_PERSON_ASKER, .paper = 2, .value = 1440};
static const itemsim_fact r9_build_11 = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 11, .item = 1,
    .step = 10, .role = 3, .place = 1, .stage = STAGETABLE_BUILD};
static const itemsim_fact r9_mock_sil = {
    .kind = ITEMSIM_FACT_ASK_SETTLED, .minute = 1441, .item = 1, .ask = 1};
static const itemsim_fact r9_mock_ovr = {
    .kind = ITEMSIM_FACT_ASK_OVERRULED, .minute = 1500, .item = 1, .ask = 1,
    .ask_answer = ASKBOOK_SEND_BACK, .person = ITEMSIM_PERSON_ASKER};
static const itemsim_fact r9_build_1501 = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 1501, .item = 1,
    .step = 10, .role = 3, .place = 1, .stage = STAGETABLE_BUILD};
static const itemsim_fact ex_reask_two = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 10, .item = 1, .ask = 2,
    .ask_kind = ASKBOOK_CONFIRM_EXAMPLES, .flag_first = true,
    .person = ITEMSIM_PERSON_ASKER, .paper = 2, .value = 1440};

static void t_r9_reask_and_overruled_sendback_refused(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 24, STAGETABLE_FULL, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_mock_one), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_mock_yes), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_mock_two), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_build_11), ITEMSIM_E_EARLY_SCREEN);
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 25, STAGETABLE_FULL, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_mock_one), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_mock_sil), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_mock_ovr), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_build_1501), ITEMSIM_E_EARLY_SCREEN);
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 26, STAGETABLE_FULL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&silent_ask), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r9_mock_yes), ITEMSIM_OK);
    CHECK(test, itemsim_kit_runner.state.meta[0].examples_confirmed);
    CHECK_EQ_U64(test, itemsim_kit_apply(&ex_reask_two), ITEMSIM_OK);
    CHECK(test, !itemsim_kit_runner.state.meta[0].examples_confirmed);
}

CTEST_SUITE("itemsim_rules",
            {"r9_no_screen_is_built_before_a_look_or_a_day", t_r9_no_screen_is_built_before_a_look_or_a_day},
            {"the_examples_of_a_silent_person_stay_not_confirmed", t_the_examples_of_a_silent_person_stay_not_confirmed},
            {"all_twenty_three_rules_covered_and_missing_reported", t_all_twenty_three_rules_covered_and_missing_reported},
            {"r22_rule_gate_refuses_gap", t_r22_rule_gate_refuses_gap},
            {"r9_reask_and_overruled_sendback_refused", t_r9_reask_and_overruled_sendback_refused})
