#include "ctest/ctest.h"
#include "lib/sim/itemsim/tests/itemsim_kit.h"

static const itemsim_item_meta *first(void) {
    return &itemsim_kit_runner.state.meta[0];
}

static itemsim_error release(uint32_t minute, bool on_copy) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_RELEASE_ORDERED, .minute = minute, .item = 1, .flag_second = on_copy};
    return itemsim_kit_apply(&fact);
}

static itemsim_error ask_approve(uint32_t minute, uint64_t ask, bool on_copy) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ASK_OPENED, .minute = minute, .item = 1, .ask = ask,
                         .ask_kind = ASKBOOK_APPROVE, .flag_second = on_copy, .person = ITEMSIM_PERSON_ASKER, .paper = ask};
    return itemsim_kit_apply(&fact);
}

static itemsim_error results_are_in(uint32_t minute) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_PAPER_CHECKED, .minute = minute, .item = 1, .flag_first = true, .place = 1, .role = 1};
    return itemsim_kit_apply(&fact);
}

static itemsim_error close_as(uint32_t minute, itembook_how how) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ITEM_CLOSED, .minute = minute, .item = 1, .close_how = how};
    return itemsim_kit_apply(&fact);
}

static itemsim_error ask_live(uint32_t minute, uint64_t ask, bool on_copy, bool undoable) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ASK_OPENED, .minute = minute, .item = 1, .ask = ask,
                         .ask_kind = ASKBOOK_LIVE_ONLY_FOR_YOU, .flag_first = undoable, .flag_second = on_copy,
                         .person = ITEMSIM_PERSON_ASKER, .paper = ask};
    return itemsim_kit_apply(&fact);
}

static itemsim_error take_back(uint32_t minute, uint64_t ask) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ASK_TAKEN_BACK, .minute = minute, .item = 1, .ask = ask,
                         .person = ITEMSIM_PERSON_ASKER, .flag_third = true};
    return itemsim_kit_apply(&fact);
}

static void open_small(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, false), ITEMSIM_OK);
}

static void reach_everybody(ctest_t *test) {
    open_small(test);
    CHECK_EQ_U64(test, release(1, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, ask_live(2, 1, false, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(3, 1, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_to_others(4), ITEMSIM_OK);
    CHECK(test, first()->live_others);
}

static void t_a_yes_to_an_older_approval_ask_approves_nothing(ctest_t *test) {
    open_small(test);
    CHECK_EQ_U64(test, release(1, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(2, 1, ASKBOOK_LIVE_ONLY_FOR_YOU), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(5, 2, ASKBOOK_LIVE_ONLY_FOR_YOU), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(6, 1, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_to_others(7), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, itemsim_kit_answer(8, 2, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_to_others(9), ITEMSIM_OK);
}

static void check_old_ask(ctest_t *test, itemsim_fact_kind kind) {
    open_small(test);
    CHECK_EQ_U64(test, itemsim_kit_ask(1, 1, ASKBOOK_APPROVE), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_do(kind, 2), ITEMSIM_OK);
    CHECK(test, itemsim_end_of(&itemsim_kit_runner.state, 1) == ITEMSIM_END_STILL_OPEN);
    CHECK_EQ_U64(test, itemsim_kit_answer(3, 1, ASKBOOK_YES), ITEMSIM_OK);
    CHECK(test, !first()->person_approved);
}

static void t_an_ask_from_before_the_release_approves_nothing(ctest_t *test) {
    check_old_ask(test, ITEMSIM_FACT_RELEASE_ORDERED);
    CHECK_EQ_U64(test, itemsim_kit_to_others(4), ITEMSIM_E_UNAPPROVED);
    check_old_ask(test, ITEMSIM_FACT_RELEASE_STOPPED);
    check_old_ask(test, ITEMSIM_FACT_ITEM_UNDONE);
}

static void t_a_yes_to_older_mockups_or_examples_counts_for_nothing(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_FULL, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_critics(1, 5), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(1, 1, ASKBOOK_LOOK_AT_MOCKUPS), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(5, 2, ASKBOOK_LOOK_AT_MOCKUPS), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(6, 1, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_step(7, 10, STAGETABLE_BUILD), ITEMSIM_E_EARLY_SCREEN);
    CHECK_EQ_U64(test, itemsim_kit_ask(8, 3, ASKBOOK_CONFIRM_EXAMPLES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(9, 4, ASKBOOK_CONFIRM_EXAMPLES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(10, 3, ASKBOOK_YES), ITEMSIM_OK);
    CHECK(test, !first()->examples_confirmed);
    CHECK_EQ_U64(test, itemsim_kit_answer(11, 4, ASKBOOK_YES), ITEMSIM_OK);
    CHECK(test, first()->examples_confirmed);
    CHECK_EQ_U64(test, itemsim_kit_answer(12, 2, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_step(13, 10, STAGETABLE_BUILD), ITEMSIM_OK);
}

static void t_nothing_goes_to_others_before_it_ran_for_one(ctest_t *test) {
    open_small(test);
    CHECK_EQ_U64(test, itemsim_kit_ask(1, 1, ASKBOOK_APPROVE), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(2, 1, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_to_others(3), ITEMSIM_E_UNAPPROVED);
    CHECK(test, !first()->live_others);
}

static void check_copy_is_gone(ctest_t *test, itemsim_fact_kind kind) {
    open_small(test);
    CHECK_EQ_U64(test, release(1, true), ITEMSIM_OK);
    CHECK(test, first()->on_copy);
    CHECK_EQ_U64(test, itemsim_kit_do(kind, 2), ITEMSIM_OK);
    CHECK_EQ_U64(test, ask_live(3, 1, true, false), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, ask_approve(3, 1, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(4, 1, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_to_others(5), ITEMSIM_E_UNAPPROVED);
}

static void t_a_stopped_copy_never_goes_to_others(ctest_t *test) {
    check_copy_is_gone(test, ITEMSIM_FACT_RELEASE_STOPPED);
    check_copy_is_gone(test, ITEMSIM_FACT_ITEM_UNDONE);
}

static void t_what_everybody_has_can_be_stopped_and_undone(ctest_t *test) {
    reach_everybody(test);
    CHECK_EQ_U64(test, itemsim_kit_do(ITEMSIM_FACT_RELEASE_STOPPED, 5), ITEMSIM_OK);
    CHECK(test, !first()->live_others);
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_OK);
    reach_everybody(test);
    CHECK_EQ_U64(test, itemsim_kit_do(ITEMSIM_FACT_ITEM_UNDONE, 5), ITEMSIM_OK);
    CHECK(test, !first()->live_others);
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_OK);
}

static void t_a_yes_is_taken_back_only_until_others_have_it(ctest_t *test) {
    reach_everybody(test);
    CHECK_EQ_U64(test, take_back(5, 1), ITEMSIM_E_ASK_REFUSED);
    CHECK_EQ_U64(test, ask_live(6, 2, false, false), ITEMSIM_E_ASK_REFUSED);
    CHECK(test, first()->live_others);
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_OK);
    open_small(test);
    CHECK_EQ_U64(test, release(1, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, ask_live(2, 1, false, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(3, 1, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, take_back(4, 1), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_to_others(5), ITEMSIM_E_UNAPPROVED);
}

static void t_the_ask_names_where_it_runs(ctest_t *test) {
    open_small(test);
    CHECK_EQ_U64(test, release(1, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, ask_live(2, 1, false, false), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, ask_live(2, 1, true, false), ITEMSIM_OK);
    open_small(test);
    CHECK_EQ_U64(test, release(1, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, ask_live(2, 1, true, false), ITEMSIM_E_BAD_FACT);
}

static void t_an_approve_ask_names_where_it_runs_too(ctest_t *test) {
    open_small(test);
    CHECK_EQ_U64(test, ask_approve(1, 1, true), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, release(1, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, ask_approve(2, 1, true), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, ask_approve(2, 1, false), ITEMSIM_OK);
    open_small(test);
    CHECK_EQ_U64(test, release(1, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, ask_approve(2, 1, false), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, ask_approve(2, 1, true), ITEMSIM_OK);
}

static void t_live_only_for_you_needs_a_change_that_runs(ctest_t *test) {
    open_small(test);
    CHECK_EQ_U64(test, ask_live(1, 1, false, false), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, ask_live(1, 1, true, false), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, release(1, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_do(ITEMSIM_FACT_RELEASE_STOPPED, 2), ITEMSIM_OK);
    CHECK_EQ_U64(test, ask_live(3, 1, false, false), ITEMSIM_E_BAD_FACT);
}

static void confirm_examples(ctest_t *test, uint32_t minute, uint64_t ask) {
    CHECK_EQ_U64(test, itemsim_kit_ask(minute, ask, ASKBOOK_CONFIRM_EXAMPLES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(minute, ask, ASKBOOK_YES), ITEMSIM_OK);
}

static void t_a_changed_example_needs_a_new_result(ctest_t *test) {
    open_small(test);
    confirm_examples(test, 1, 1);
    CHECK_EQ_U64(test, results_are_in(2), ITEMSIM_OK);
    confirm_examples(test, 3, 2);
    CHECK_EQ_U64(test, close_as(4, ITEMBOOK_DONE), ITEMSIM_E_APPROVAL_MISSING_EX);
    CHECK_EQ_U64(test, results_are_in(5), ITEMSIM_OK);
    CHECK_EQ_U64(test, close_as(6, ITEMBOOK_DONE), ITEMSIM_OK);
}

static void t_a_changed_example_ends_the_approval_before_it(ctest_t *test) {
    open_small(test);
    confirm_examples(test, 1, 1);
    CHECK_EQ_U64(test, results_are_in(2), ITEMSIM_OK);
    CHECK_EQ_U64(test, release(3, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, ask_live(4, 2, false, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(5, 2, ASKBOOK_YES), ITEMSIM_OK);
    confirm_examples(test, 6, 3);
    CHECK_EQ_U64(test, itemsim_kit_to_others(7), ITEMSIM_E_APPROVAL_MISSING_EX);
    CHECK_EQ_U64(test, results_are_in(8), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_to_others(9), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, close_as(9, ITEMBOOK_APPROVED), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, ask_live(10, 4, false, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(11, 4, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_to_others(12), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(13, 5, ASKBOOK_CONFIRM_EXAMPLES), ITEMSIM_E_APPROVAL_MISSING_EX);
}

static void leave_examples_silent(ctest_t *test, uint32_t minute, uint64_t ask) {
    itemsim_fact silent = {.kind = ITEMSIM_FACT_ASK_SETTLED, .minute = minute + ITEMSIM_DAY_MINUTES, .item = 1, .ask = ask};
    CHECK_EQ_U64(test, itemsim_kit_ask(minute, ask, ASKBOOK_CONFIRM_EXAMPLES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&silent), ITEMSIM_OK);
    CHECK(test, first()->examples_silent && !first()->examples_confirmed);
}

static void run_for_one_with_a_yes(ctest_t *test, uint32_t minute, uint64_t ask) {
    CHECK_EQ_U64(test, release(minute, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, ask_live(minute, ask, false, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(minute, ask, ASKBOOK_YES), ITEMSIM_OK);
}

static void t_silent_examples_reach_others_only_with_a_result(ctest_t *test) {
    open_small(test);
    leave_examples_silent(test, 1, 1);
    run_for_one_with_a_yes(test, 1500, 2);
    CHECK_EQ_U64(test, itemsim_kit_to_others(1501), ITEMSIM_E_APPROVAL_MISSING_EX);
    CHECK_EQ_U64(test, close_as(1501, ITEMBOOK_DONE), ITEMSIM_E_APPROVAL_MISSING_EX);
    CHECK_EQ_U64(test, results_are_in(1502), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_to_others(1503), ITEMSIM_OK);
}

static void t_silence_about_changed_examples_needs_a_new_result(ctest_t *test) {
    open_small(test);
    leave_examples_silent(test, 1, 1);
    leave_examples_silent(test, 1500, 2);
    run_for_one_with_a_yes(test, 3000, 3);
    CHECK_EQ_U64(test, itemsim_kit_to_others(3001), ITEMSIM_E_APPROVAL_MISSING_EX);
    CHECK_EQ_U64(test, results_are_in(3002), ITEMSIM_OK);
    leave_examples_silent(test, 3003, 4);
    run_for_one_with_a_yes(test, 4500, 5);
    CHECK_EQ_U64(test, itemsim_kit_to_others(4501), ITEMSIM_E_APPROVAL_MISSING_EX);
    CHECK_EQ_U64(test, results_are_in(4502), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_to_others(4503), ITEMSIM_OK);
}

static void t_the_start_of_a_share_is_recorded(ctest_t *test) {
    itemsim_fact shared = {.kind = ITEMSIM_FACT_RELEASE_ORDERED, .minute = 1, .item = 1, .flag_second = true, .flag_fourth = true};
    open_small(test);
    CHECK_EQ_U64(test, itemsim_kit_apply(&shared), ITEMSIM_OK);
    CHECK(test, first()->share_started && first()->on_copy && !first()->live_for_one);
    CHECK_EQ_U64(test, release(2, true), ITEMSIM_OK);
    CHECK(test, !first()->share_started && first()->on_copy);
}

static void t_an_answer_about_another_paper_is_refused(ctest_t *test) {
    itemsim_fact other = {.kind = ITEMSIM_FACT_ASK_ANSWERED, .minute = 3, .item = 1, .ask = 1,
                          .ask_answer = ASKBOOK_YES, .person = ITEMSIM_PERSON_ASKER, .paper = 9};
    open_small(test);
    CHECK_EQ_U64(test, release(1, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, ask_live(2, 1, false, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&other), ITEMSIM_E_ASK_REFUSED);
    other.paper = 1;
    CHECK_EQ_U64(test, itemsim_kit_apply(&other), ITEMSIM_OK);
    CHECK(test, first()->person_approved);
}

CTEST_SUITE("itemsim_release",
            {"a_yes_to_an_older_approval_ask_approves_nothing", t_a_yes_to_an_older_approval_ask_approves_nothing},
            {"an_ask_from_before_the_release_approves_nothing", t_an_ask_from_before_the_release_approves_nothing},
            {"a_yes_to_older_mockups_or_examples_counts_for_nothing", t_a_yes_to_older_mockups_or_examples_counts_for_nothing},
            {"nothing_goes_to_others_before_it_ran_for_one", t_nothing_goes_to_others_before_it_ran_for_one},
            {"a_stopped_copy_never_goes_to_others", t_a_stopped_copy_never_goes_to_others},
            {"what_everybody_has_can_be_stopped_and_undone", t_what_everybody_has_can_be_stopped_and_undone},
            {"a_yes_is_taken_back_only_until_others_have_it", t_a_yes_is_taken_back_only_until_others_have_it},
            {"the_ask_names_where_it_runs", t_the_ask_names_where_it_runs},
            {"an_approve_ask_names_where_it_runs_too", t_an_approve_ask_names_where_it_runs_too},
            {"live_only_for_you_needs_a_change_that_runs", t_live_only_for_you_needs_a_change_that_runs},
            {"a_changed_example_needs_a_new_result", t_a_changed_example_needs_a_new_result},
            {"a_changed_example_ends_the_approval_before_it", t_a_changed_example_ends_the_approval_before_it},
            {"silent_examples_reach_others_only_with_a_result", t_silent_examples_reach_others_only_with_a_result},
            {"silence_about_changed_examples_needs_a_new_result", t_silence_about_changed_examples_needs_a_new_result},
            {"the_start_of_a_share_is_recorded", t_the_start_of_a_share_is_recorded},
            {"an_answer_about_another_paper_is_refused", t_an_answer_about_another_paper_is_refused})
