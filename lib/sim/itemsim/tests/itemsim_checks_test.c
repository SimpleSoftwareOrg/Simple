#include "ctest/ctest.h"
#include "lib/sim/itemsim/tests/itemsim_kit.h"

#include <string.h>

static itemsim_state saved_state;

static const stagetable_row bad_rows[] = {
    {
        .stage = STAGETABLE_INVESTIGATE,
        .name = "loop",
        .worker = STAGETABLE_AGENT,
        .doer = "investigator",
        .gets = STAGETABLE_WORDS,
        .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_INVESTIGATE, STAGETABLE_INVESTIGATE, STAGETABLE_INVESTIGATE, STAGETABLE_INVESTIGATE,
                   STAGETABLE_INVESTIGATE, STAGETABLE_INVESTIGATE, STAGETABLE_INVESTIGATE, STAGETABLE_INVESTIGATE,
                   STAGETABLE_INVESTIGATE},
        .undone = STAGETABLE_STAYS,
    },
};

static const stagetable bad_table = {
    .own = {bad_rows, 1},
    .work = STAGETABLE_INVESTIGATE,
};

static const stagetable_step small_to_results[] = {
    STAGETABLE_EXAMPLES, STAGETABLE_REPAIR, STAGETABLE_RULE_CHECK,
    STAGETABLE_READERS, STAGETABLE_LANDED, STAGETABLE_LIVE_FOR_ONE,
    STAGETABLE_EXAMPLE_RESULTS,
};

static const itemsim_fact r2_ex_ask = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 0, .item = 1, .ask = 1,
    .ask_kind = ASKBOOK_CONFIRM_EXAMPLES, .flag_first = true,
    .person = ITEMSIM_PERSON_ASKER, .paper = 1, .value = 1440};
static const itemsim_fact r2_ex_yes = {
    .kind = ITEMSIM_FACT_ASK_ANSWERED, .minute = 1, .item = 1, .ask = 1,
    .ask_answer = ASKBOOK_YES, .person = ITEMSIM_PERSON_ASKER};
static const itemsim_fact r2_paper_bad = {
    .kind = ITEMSIM_FACT_PAPER_CHECKED, .minute = 1, .item = 1,
    .flag_first = true, .stage_answer = STAGETABLE_DONE, .place = 3, .role = 2};
static const itemsim_fact r2_move_app = {
    .kind = ITEMSIM_FACT_ITEM_MOVED, .minute = 2, .item = 1, .stage = STAGETABLE_APPROVAL};
static const itemsim_fact missing_report = {
    .kind = ITEMSIM_FACT_PAPER_CHECKED, .minute = 1, .item = 1, .flag_first = false, .stage_answer = STAGETABLE_DONE};
static const itemsim_fact no_change_report = {
    .kind = ITEMSIM_FACT_PAPER_CHECKED, .minute = 1, .item = 1, .flag_first = true, .stage_answer = STAGETABLE_NO_CHANGE};
static const itemsim_fact step_one = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 1, .item = 1, .step = 10, .role = 3, .place = 1, .stage = STAGETABLE_REPAIR};
static const itemsim_fact step_two = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 2, .item = 1, .step = 11, .role = 3, .place = 1, .stage = STAGETABLE_REPAIR};
static const itemsim_fact close_one = {
    .kind = ITEMSIM_FACT_ITEM_CLOSED, .minute = 1, .item = 1, .close_how = ITEMBOOK_DONE};
static const itemsim_fact move_closed = {
    .kind = ITEMSIM_FACT_ITEM_MOVED, .minute = 2, .item = 1, .stage = STAGETABLE_REPAIR};
static const itemsim_fact mark_closed = {
    .kind = ITEMSIM_FACT_PAPER_MARKED, .minute = 2, .item = 1};
static const itemsim_fact rel_closed = {
    .kind = ITEMSIM_FACT_RELEASE_ENDED, .minute = 2, .item = 1};
static const itemsim_fact ask_closed = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 2, .item = 1, .ask = 9, .ask_kind = ASKBOOK_CHOOSE};
static const itemsim_fact hold_closed = {
    .kind = ITEMSIM_FACT_ITEM_FOLDERS, .minute = 2, .item = 1, .folder_slot = 0, .flag_first = true};
static const itemsim_fact early_release = {
    .kind = ITEMSIM_FACT_RELEASE_ORDERED, .minute = 1, .item = 2, .flag_third = true};
static const itemsim_fact dup_cause_item = {
    .kind = ITEMSIM_FACT_ITEM_OPENED, .minute = 1, .item = 3, .cause = 14,
    .item_kind = ITEMBOOK_WISH, .origin = ITEMBOOK_OWNER,
    .sight = ITEMBOOK_PUBLIC, .table_kind = STAGETABLE_SMALL};
static const itemsim_fact hold_one = {
    .kind = ITEMSIM_FACT_ITEM_FOLDERS, .minute = 1, .item = 1, .folder_slot = 0, .flag_first = true};
static const itemsim_fact hold_two = {
    .kind = ITEMSIM_FACT_ITEM_FOLDERS, .minute = 2, .item = 2, .folder_slot = 0, .flag_first = true};
static const itemsim_fact hold_oob = {
    .kind = ITEMSIM_FACT_ITEM_FOLDERS, .minute = 2, .item = 2, .folder_slot = 4, .flag_first = true};
static const itemsim_fact extra_step = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 1, .item = 1,
    .step = 99, .role = 99, .place = 1, .stage = STAGETABLE_REPAIR};
static const itemsim_fact unopened_mark = {
    .kind = ITEMSIM_FACT_PAPER_MARKED, .minute = 1, .item = 999};
static const itemsim_fact extra_item = {
    .kind = ITEMSIM_FACT_ITEM_OPENED, .minute = 1, .item = 65, .cause = 65,
    .item_kind = ITEMBOOK_WISH, .origin = ITEMBOOK_OWNER,
    .sight = ITEMBOOK_PUBLIC, .table_kind = STAGETABLE_SMALL};
static const itemsim_fact jump_rel = {.kind = ITEMSIM_FACT_RELEASE_ORDERED, .minute = 1, .item = 1};
static const itemsim_fact jump_move = {
    .kind = ITEMSIM_FACT_ITEM_MOVED, .minute = 2, .item = 1, .stage = STAGETABLE_TO_MORE_PEOPLE};
static const itemsim_fact jump_app_open = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 3, .item = 1, .ask = 1,
    .ask_kind = ASKBOOK_LIVE_ONLY_FOR_YOU, .person = ITEMSIM_PERSON_ASKER, .paper = 1};
static const itemsim_fact jump_rel_end = {
    .kind = ITEMSIM_FACT_RELEASE_ENDED, .minute = 4, .item = 1, .flag_third = true};
static const itemsim_fact pkg_ask_open = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 1, .item = 1, .ask = 1,
    .ask_kind = ASKBOOK_CHOOSE, .flag_first = true, .person = ITEMSIM_PERSON_ASKER,
    .paper = 1, .value = 1440};
static const itemsim_fact pkg_ask_want = {
    .kind = ITEMSIM_FACT_ASK_WANTED, .minute = 1441, .item = 1, .ask = 1,
    .ask_kind = ASKBOOK_CHOOSE, .person = ITEMSIM_PERSON_ASKER};
static const itemsim_fact pkg_close = {
    .kind = ITEMSIM_FACT_ITEM_CLOSED, .minute = 1442, .item = 1, .close_how = ITEMBOOK_DROPPED};
static const itemsim_fact pkg_rev_ok = {
    .kind = ITEMSIM_FACT_PAPER_REVIEW_WANTED, .minute = 1, .item = 2, .value = 4, .extra = 1};
static const itemsim_fact pkg_rev_bad = {
    .kind = ITEMSIM_FACT_PAPER_REVIEW_WANTED, .minute = 1, .item = 2, .value = 100, .extra = 1};
static const itemsim_fact pkg_child = {
    .kind = ITEMSIM_FACT_ITEM_OPENED, .minute = 1, .item = 3, .parent = 2,
    .item_kind = ITEMBOOK_PART, .origin = ITEMBOOK_OWNER,
    .sight = ITEMBOOK_PUBLIC, .table_kind = STAGETABLE_PART};
static const itemsim_fact pkg_up = {
    .kind = ITEMSIM_FACT_ITEM_UNDONE, .minute = 2, .item = 3, .flag_first = true};
static const itemsim_fact pkg_need = {
    .kind = ITEMSIM_FACT_ITEM_NEEDS, .minute = 2, .item = 4, .other = 2, .value = 1, .flag_first = true};
static const itemsim_fact pkg_rank_wait = {
    .kind = ITEMSIM_FACT_ITEM_RANKED, .minute = 3, .item = 4, .order_level = ITEMORDER_HIGH};
static const itemsim_fact pkg_step_go = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 3, .item = 2, .step = 7, .role = 3,
    .place = 1, .stage = STAGETABLE_DESIGN};
static const itemsim_fact pkg_rank_go = {
    .kind = ITEMSIM_FACT_ITEM_RANKED, .minute = 4, .item = 2, .order_level = ITEMORDER_HIGH};

static itemsim_error walk_small_to_results(uint64_t item) {
    for (size_t index = 0; index < sizeof small_to_results / sizeof small_to_results[0]; index++) {
        itemsim_fact move = {.kind = ITEMSIM_FACT_ITEM_MOVED, .minute = 1, .item = item, .stage = small_to_results[index]};
        itemsim_error err = itemsim_kit_apply(&move);
        if (err != ITEMSIM_OK) return err;
    }
    return ITEMSIM_OK;
}

static void t_a_thing_that_waits_for_nothing_is_found(ctest_t *test) {
    CHECK_EQ_U64(test, itemsim_check_table(stagetable_of(STAGETABLE_FULL)), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_check_table(&bad_table), ITEMSIM_E_TABLE_UNSOUND);
}

static void t_r2_the_confirmed_examples_are_the_test_at_the_approval(ctest_t *test) {
    CHECK_EQ_U64(test, itemsim_check_approval_page(3, 2), ITEMSIM_E_APPROVAL_MISSING_EX);
    CHECK_EQ_U64(test, itemsim_check_approval_page(3, 3), ITEMSIM_OK);
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 10, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r2_ex_ask), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r2_ex_yes), ITEMSIM_OK);
    CHECK_EQ_U64(test, walk_small_to_results(1), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r2_paper_bad), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r2_move_app), ITEMSIM_E_APPROVAL_MISSING_EX);
    itemsim_kit_runner.state.meta[0].live_others = true;
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_E_APPROVAL_MISSING_EX);
}

static void t_a_program_that_ends_without_a_report_has_checked_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, itemsim_check_program_report(false, STAGETABLE_DONE), ITEMSIM_E_NO_REPORT);
    CHECK_EQ_U64(test, itemsim_check_program_report(false, STAGETABLE_NO_CHANGE), ITEMSIM_E_NO_REPORT);
    CHECK_EQ_U64(test, itemsim_check_program_report(true, STAGETABLE_NO_CHANGE), ITEMSIM_E_NO_REPORT);
    CHECK_EQ_U64(test, itemsim_check_program_report(true, STAGETABLE_DONE), ITEMSIM_OK);
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 11, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&missing_report), ITEMSIM_E_NO_REPORT);
    CHECK_EQ_U64(test, itemsim_kit_apply(&no_change_report), ITEMSIM_E_NO_REPORT);
}

static void t_at_most_one_running_step_refuses_two(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 12, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&step_one), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&step_two), ITEMSIM_E_DOUBLE_STEP);
}

static void t_closed_and_early_release_refused(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 13, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&close_one), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&move_closed), ITEMSIM_E_CLOSED_CHANGED);
    CHECK_EQ_U64(test, itemsim_kit_apply(&mark_closed), ITEMSIM_E_CLOSED_CHANGED);
    CHECK_EQ_U64(test, itemsim_kit_apply(&rel_closed), ITEMSIM_E_CLOSED_CHANGED);
    CHECK_EQ_U64(test, itemsim_kit_apply(&ask_closed), ITEMSIM_E_CLOSED_CHANGED);
    CHECK_EQ_U64(test, itemsim_kit_apply(&hold_closed), ITEMSIM_E_CLOSED_CHANGED);
    CHECK_EQ_U64(test, itemsim_kit_open_item(2, 14, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&early_release), ITEMSIM_E_EARLY_RELEASE);
}

static void t_duplicate_cause_and_folder_hold_refused(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 14, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_open_item(2, 15, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&dup_cause_item), ITEMSIM_E_BOOK_REFUSED);
    CHECK_EQ_U64(test, itemsim_kit_apply(&hold_oob), ITEMSIM_E_FOLDER_REFUSED);
    CHECK_EQ_U64(test, itemsim_kit_apply(&hold_one), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&hold_two), ITEMSIM_E_FOLDER_REFUSED);
}

static void t_refused_facts_change_no_byte(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, false), ITEMSIM_OK);
    for (uint32_t index = 0; index < ITEMSIM_ACTIVE_MOST; index++) {
        itemsim_fact step = {.kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 1, .item = 1,
                             .step = index + 1u, .role = index + 1u, .place = 1, .stage = STAGETABLE_REPAIR};
        CHECK_EQ_U64(test, itemsim_kit_apply(&step), ITEMSIM_OK);
    }
    saved_state = itemsim_kit_runner.state;
    CHECK_EQ_U64(test, itemsim_kit_apply(&extra_step), ITEMSIM_E_LOG_FULL);
    CHECK_EQ_U64(test, (uint64_t)memcmp(&itemsim_kit_runner.state, &saved_state, sizeof saved_state), 0);
    CHECK_EQ_U64(test, itemsim_kit_apply(&unopened_mark), ITEMSIM_E_CLOSED_CHANGED);
    CHECK_EQ_U64(test, (uint64_t)memcmp(&itemsim_kit_runner.state, &saved_state, sizeof saved_state), 0);
    itemsim_kit_reset();
    for (uint32_t index = 0; index < ITEMSIM_ROWS; index++) {
        CHECK_EQ_U64(test, itemsim_kit_open_item(index + 1u, index + 1u, STAGETABLE_SMALL, false), ITEMSIM_OK);
    }
    saved_state = itemsim_kit_runner.state;
    CHECK_EQ_U64(test, itemsim_kit_apply(&extra_item), ITEMSIM_E_LOG_FULL);
    CHECK_EQ_U64(test, (uint64_t)memcmp(&itemsim_kit_runner.state, &saved_state, sizeof saved_state), 0);
}

static void t_live_others_and_stage_jump_refused(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 50, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&jump_rel), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&jump_move), ITEMSIM_E_BAD_STAGE);
    CHECK_EQ_U64(test, walk_small_to_results(1), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&jump_move), ITEMSIM_E_BAD_STAGE);
    CHECK_EQ_U64(test, itemsim_kit_apply(&jump_app_open), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&jump_rel_end), ITEMSIM_E_UNAPPROVED);
    itemsim_kit_runner.state.meta[0].live_others = true;
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_E_UNAPPROVED);
}

static void t_ask_wanted_and_close_asks(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 60, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_ask_open), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_ask_want), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_runner.state.asks.open, 1);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_close), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_runner.state.asks.open, 0);
}

static void t_joined_packages_apply_outputs(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(2, 61, STAGETABLE_FULL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_rev_ok), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_runner.state.reviews_listed, 1);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_rev_bad), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_child), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_up), ITEMSIM_OK);
    CHECK(test, itemsim_kit_runner.state.meta[0].needs_redesign && itemsim_kit_runner.state.meta[1].paused);
    CHECK_EQ_U64(test, itemsim_kit_open_item(4, 62, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_need), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_rank_wait), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_runner.state.meta[2].order_reason, ITEMORDER_WAITS_FOR_ITEM);
    CHECK(test, !itemsim_kit_runner.state.meta[2].order_ready);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_step_go), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_rank_go), ITEMSIM_OK);
    CHECK(test, itemsim_kit_runner.state.meta[0].order_ready && itemsim_kit_runner.state.steps[0].active);
}

static const itemsim_fact xitem_ask_choose = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 1, .item = 1, .ask = 1,
    .ask_kind = ASKBOOK_CHOOSE, .flag_first = true,
    .person = ITEMSIM_PERSON_ASKER, .paper = 1, .value = 1440};
static const itemsim_fact xitem_ans_choose = {
    .kind = ITEMSIM_FACT_ASK_ANSWERED, .minute = 2, .item = 1, .ask = 1,
    .ask_answer = ASKBOOK_CHOICE, .value = 1, .person = ITEMSIM_PERSON_ASKER};
static const itemsim_fact xitem_close_one = {
    .kind = ITEMSIM_FACT_ITEM_CLOSED, .minute = 3, .item = 1, .close_how = ITEMBOOK_DONE};
static const itemsim_fact xitem_takeback_two = {
    .kind = ITEMSIM_FACT_ASK_TAKEN_BACK, .minute = 4, .item = 2, .ask = 1,
    .person = ITEMSIM_PERSON_ASKER, .flag_third = true};
static const itemsim_fact xitem_ask_mock = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 1, .item = 1, .ask = 1,
    .ask_kind = ASKBOOK_LOOK_AT_MOCKUPS, .flag_first = true,
    .person = ITEMSIM_PERSON_ASKER, .paper = 1, .value = 1440};
static const itemsim_fact xitem_ans_mock_two = {
    .kind = ITEMSIM_FACT_ASK_ANSWERED, .minute = 2, .item = 2, .ask = 1,
    .ask_answer = ASKBOOK_YES, .person = ITEMSIM_PERSON_ASKER};
static const itemsim_fact xitem_build_two = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 3, .item = 2,
    .step = 10, .role = 3, .place = 1, .stage = STAGETABLE_BUILD};
static const itemsim_fact r2_paper_ok = {
    .kind = ITEMSIM_FACT_PAPER_CHECKED, .minute = 1, .item = 1,
    .flag_first = true, .stage_answer = STAGETABLE_DONE, .place = 3, .role = 3};
static const itemsim_fact r2_paper_drop = {
    .kind = ITEMSIM_FACT_PAPER_CHECKED, .minute = 3, .item = 1,
    .flag_first = true, .stage_answer = STAGETABLE_DONE, .place = 3, .role = 2};
static const itemsim_fact no_paper_dec = {
    .kind = ITEMSIM_FACT_ASK_DECIDED, .minute = 2, .item = 1, .ask = 1,
    .ask_answer = ASKBOOK_CHOICE, .value = 1, .paper = 0};
static const itemsim_fact no_paper_app = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 2, .item = 1, .ask = 2,
    .ask_kind = ASKBOOK_APPROVE, .person = ITEMSIM_PERSON_ASKER, .paper = 0};
static const itemsim_fact bad_table_move = {
    .kind = ITEMSIM_FACT_ITEM_MOVED, .minute = 1, .item = 1,
    .stage = STAGETABLE_EXAMPLES, .table_kind = STAGETABLE_INCIDENT, .flag_first = false};
static const itemsim_fact bad_table_grew = {
    .kind = ITEMSIM_FACT_ITEM_MOVED, .minute = 1, .item = 1,
    .stage = STAGETABLE_SYSTEMS, .table_kind = STAGETABLE_INCIDENT, .flag_first = true};
static const itemsim_fact paused_step = {
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 3, .item = 3,
    .step = 10, .role = 3, .place = 1, .stage = STAGETABLE_BUILD};

static void t_cross_item_ask_mutation_refused(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 70, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_open_item(2, 71, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&xitem_ask_choose), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&xitem_ans_choose), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&xitem_close_one), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&xitem_takeback_two), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, itemsim_kit_runner.state.asks.open, 0);
    CHECK(test, !itemsim_kit_runner.state.meta[1].taken_back);
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 72, STAGETABLE_FULL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_open_item(2, 73, STAGETABLE_FULL, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&xitem_ask_mock), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&xitem_ans_mock_two), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, itemsim_kit_apply(&xitem_build_two), ITEMSIM_E_EARLY_SCREEN);
}

static void check_protected_standing(ctest_t *test, askbook_kind kind) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 74, STAGETABLE_SMALL, false), ITEMSIM_OK);
    itemsim_kit_runner.state.asks.count = 1;
    itemsim_kit_runner.state.asks.asks[0].question.kind = kind;
    itemsim_kit_runner.state.asks.asks[0].question.undo = ASKBOOK_LASTS;
    itemsim_kit_runner.state.asks.asks[0].settled.how = ASKBOOK_BY_STANDING_YES;
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_E_UNAPPROVED);
}

static void t_protected_and_lasting_asks_checked(ctest_t *test) {
    check_protected_standing(test, ASKBOOK_PUBLIC_TEXT);
    check_protected_standing(test, ASKBOOK_DELETE_FOR_GOOD);
    check_protected_standing(test, ASKBOOK_KEY_RIGHT_MACHINE);
    check_protected_standing(test, ASKBOOK_VERSION_FOR_ALL);
    check_protected_standing(test, ASKBOOK_CHOOSE);
    itemsim_kit_runner.state.asks.asks[0].settled.how = ASKBOOK_BY_SILENCE;
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_E_SILENT_PUBLIC);
    itemsim_kit_runner.state.asks.asks[0].settled.how = ASKBOOK_BY_AGENT;
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_E_SILENT_PUBLIC);
    itemsim_kit_runner.state.asks.asks[0].settled.how = ASKBOOK_BY_LIMIT;
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_E_SILENT_PUBLIC);
}

static void t_r2_confirmed_examples_and_approval_regression(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 75, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r2_ex_ask), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r2_ex_yes), ITEMSIM_OK);
    CHECK_EQ_U64(test, walk_small_to_results(1), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r2_move_app), ITEMSIM_E_APPROVAL_MISSING_EX);
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 76, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r2_paper_ok), ITEMSIM_OK);
    CHECK_EQ_U64(test, walk_small_to_results(1), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r2_move_app), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r2_paper_drop), ITEMSIM_E_APPROVAL_MISSING_EX);
    CHECK_EQ_U64(test, itemsim_kit_runner.state.meta[0].example_results, 3);
    itemsim_kit_runner.state.meta[0].example_results = 2;
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_E_APPROVAL_MISSING_EX);
}

static void t_ask_table_and_pause_refused(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 77, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&bad_table_move), ITEMSIM_E_BAD_STAGE);
    CHECK_EQ_U64(test, itemsim_kit_apply(&bad_table_grew), ITEMSIM_E_BAD_STAGE);
    CHECK_EQ_U64(test, itemsim_kit_apply(&xitem_ask_choose), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&no_paper_dec), ITEMSIM_E_ASK_REFUSED);
    CHECK_EQ_U64(test, itemsim_kit_apply(&no_paper_app), ITEMSIM_E_ASK_REFUSED);
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(2, 78, STAGETABLE_FULL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_child), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&pkg_up), ITEMSIM_OK);
    CHECK(test, itemsim_kit_runner.state.meta[1].paused);
    CHECK_EQ_U64(test, itemsim_kit_apply(&paused_step), ITEMSIM_E_BAD_STAGE);
}

CTEST_SUITE("itemsim_checks",
            {"a_thing_that_waits_for_nothing_is_found", t_a_thing_that_waits_for_nothing_is_found},
            {"r2_the_confirmed_examples_are_the_test_at_the_approval", t_r2_the_confirmed_examples_are_the_test_at_the_approval},
            {"a_program_that_ends_without_a_report_has_checked_nothing", t_a_program_that_ends_without_a_report_has_checked_nothing},
            {"at_most_one_running_step_refuses_two", t_at_most_one_running_step_refuses_two},
            {"closed_and_early_release_refused", t_closed_and_early_release_refused},
            {"duplicate_cause_and_folder_hold_refused", t_duplicate_cause_and_folder_hold_refused},
            {"refused_facts_change_no_byte", t_refused_facts_change_no_byte},
            {"live_others_and_stage_jump_refused", t_live_others_and_stage_jump_refused},
            {"ask_wanted_and_close_asks", t_ask_wanted_and_close_asks},
            {"joined_packages_apply_outputs", t_joined_packages_apply_outputs},
            {"cross_item_ask_mutation_refused", t_cross_item_ask_mutation_refused},
            {"protected_and_lasting_asks_checked", t_protected_and_lasting_asks_checked},
            {"r2_confirmed_examples_and_approval_regression", t_r2_confirmed_examples_and_approval_regression},
            {"ask_table_and_pause_refused", t_ask_table_and_pause_refused})
