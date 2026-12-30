#include "ctest/ctest.h"
#include "lib/sim/itemsim/tests/itemsim_kit.h"

static const stagetable_step way_to_results[] = {
    STAGETABLE_EXAMPLES, STAGETABLE_REPAIR, STAGETABLE_RULE_CHECK, STAGETABLE_READERS,
    STAGETABLE_LANDED, STAGETABLE_LIVE_FOR_ONE, STAGETABLE_EXAMPLE_RESULTS, STAGETABLE_APPROVAL};

static const itemsim_item_meta *first(void) {
    return &itemsim_kit_runner.state.meta[0];
}

static itemsim_error open_as(uint64_t item, uint64_t parent, stagetable_kind table, itembook_origin origin) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ITEM_OPENED, .item = item, .parent = parent, .cause = item,
                         .item_kind = parent == 0 ? ITEMBOOK_WISH : ITEMBOOK_PART, .origin = origin,
                         .sight = ITEMBOOK_PUBLIC, .table_kind = table, .paper = item};
    return itemsim_kit_apply(&fact);
}

static itemsim_error open_at(stagetable_kind table, stagetable_step stage) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ITEM_OPENED, .item = 1, .cause = 1, .table_kind = table, .stage = stage};
    return itemsim_kit_apply(&fact);
}

static itemsim_error step_of(uint64_t item, uint64_t step, stagetable_step stage, bool early) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 1, .item = item, .step = step,
                         .role = 3, .place = 1, .stage = stage, .flag_first = early};
    return itemsim_kit_apply(&fact);
}

static itemsim_error end_step(uint64_t item, uint64_t step, itembook_costs costs) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ITEM_STEP_ENDED, .minute = 1, .item = item, .step = step, .step_costs = costs};
    return itemsim_kit_apply(&fact);
}

static itemsim_error owner_answers(uint64_t ask, askbook_answer answer) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ASK_ANSWERED, .minute = 2, .item = 1, .ask = ask,
                         .ask_answer = answer, .person = ITEMSIM_PERSON_OWNER, .flag_first = true};
    return itemsim_kit_apply(&fact);
}

static itemsim_error close_as(uint64_t item, itembook_how how) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ITEM_CLOSED, .minute = 3, .item = item, .close_how = how};
    return itemsim_kit_apply(&fact);
}

static void walk(ctest_t *test, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, itemsim_kit_move(1, way_to_results[index]), ITEMSIM_OK);
    }
}

static void t_an_item_opens_only_at_the_first_stage_of_a_known_table(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, open_at(STAGETABLE_KINDS, STAGETABLE_NOWHERE), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, open_at(STAGETABLE_SMALL, STAGETABLE_STAGES), ITEMSIM_E_WAITS_FOR_NOTHING);
    CHECK_EQ_U64(test, open_at(STAGETABLE_SMALL, STAGETABLE_BUILD), ITEMSIM_E_WAITS_FOR_NOTHING);
    CHECK_EQ_U64(test, open_at(STAGETABLE_SMALL, STAGETABLE_TO_MORE_PEOPLE), ITEMSIM_E_BAD_STAGE);
    CHECK_EQ_U64(test, itemsim_kit_runner.state.meta_count, 0);
    CHECK_EQ_U64(test, open_at(STAGETABLE_SMALL, STAGETABLE_ANALYSIS), ITEMSIM_OK);
    itemsim_kit_runner.state.meta[0].stage = STAGETABLE_BUILD;
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_E_WAITS_FOR_NOTHING);
}

static void t_a_landed_small_item_does_not_grow(ctest_t *test) {
    itemsim_fact grow = {.kind = ITEMSIM_FACT_ITEM_MOVED, .minute = 2, .item = 1, .stage = STAGETABLE_LANDED,
                         .table_kind = STAGETABLE_FULL, .flag_first = true};
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, false), ITEMSIM_OK);
    walk(test, 5);
    CHECK_EQ_U64(test, itemsim_kit_apply(&grow), ITEMSIM_E_BAD_STAGE);
    CHECK_EQ_U64(test, first()->table_kind, STAGETABLE_SMALL);
}

static void t_a_step_without_a_stage_works_at_the_stage_of_its_item(ctest_t *test) {
    itemsim_fact silent = {.kind = ITEMSIM_FACT_ASK_SETTLED, .minute = 1441, .item = 1, .ask = 1};
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(1, 1, ASKBOOK_LOOK_AT_MOCKUPS), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&silent), ITEMSIM_OK);
    walk(test, 2);
    CHECK_EQ_U64(test, itemsim_kit_ask(1443, 2, ASKBOOK_LOOK_AT_MOCKUPS), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_step(1444, 10, STAGETABLE_NOWHERE), ITEMSIM_E_EARLY_SCREEN);
    CHECK_EQ_U64(test, itemsim_kit_step(1444, 10, STAGETABLE_STAGES), ITEMSIM_E_BAD_STAGE);
    CHECK_EQ_U64(test, itemsim_kit_step(2883, 10, STAGETABLE_NOWHERE), ITEMSIM_OK);
}

static void t_the_day_of_the_mockups_starts_anew(ctest_t *test) {
    itemsim_fact back = {.kind = ITEMSIM_FACT_ASK_TAKEN_BACK, .minute = 2500, .item = 1, .ask = 1,
                         .person = ITEMSIM_PERSON_ASKER, .flag_third = true};
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(1, 1, ASKBOOK_LOOK_AT_MOCKUPS), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(1000, 1, ASKBOOK_LATER), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_step(2439, 10, STAGETABLE_REPAIR), ITEMSIM_E_EARLY_SCREEN);
    CHECK_EQ_U64(test, itemsim_kit_answer(2440, 1, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&back), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_step(3939, 10, STAGETABLE_REPAIR), ITEMSIM_E_EARLY_SCREEN);
    CHECK_EQ_U64(test, itemsim_kit_step(3940, 10, STAGETABLE_REPAIR), ITEMSIM_OK);
}

static void t_a_foreign_item_waits_for_the_yes_of_an_owner(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, open_as(1, 0, STAGETABLE_FULL, ITEMBOOK_FOREIGN), ITEMSIM_OK);
    CHECK_EQ_U64(test, open_as(2, 1, STAGETABLE_PART, ITEMBOOK_OWNER), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_end_of(&itemsim_kit_runner.state, 1), ITEMSIM_END_WAITING_PERSON);
    CHECK_EQ_U64(test, step_of(1, 10, STAGETABLE_ANALYSIS, false), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, step_of(2, 11, STAGETABLE_DESIGN, false), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, itemsim_kit_move(1, STAGETABLE_EXAMPLES), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, itemsim_kit_do(ITEMSIM_FACT_RELEASE_ORDERED, 1), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, close_as(2, ITEMBOOK_DONE), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, itemsim_kit_ask(1, 1, ASKBOOK_START_THIS), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(1, 1, ASKBOOK_YES), ITEMSIM_E_ASK_REFUSED);
    CHECK_EQ_U64(test, owner_answers(1, ASKBOOK_SEND_BACK), ITEMSIM_OK);
    CHECK_EQ_U64(test, step_of(1, 10, STAGETABLE_ANALYSIS, false), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, itemsim_kit_ask(2, 2, ASKBOOK_START_THIS), ITEMSIM_OK);
    CHECK_EQ_U64(test, owner_answers(2, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, step_of(1, 10, STAGETABLE_ANALYSIS, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, step_of(2, 11, STAGETABLE_DESIGN, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, close_as(2, ITEMBOOK_DONE), ITEMSIM_OK);
}

static void t_a_yes_of_somebody_else_starts_nothing_foreign(ctest_t *test) {
    itemsim_fact ask = {.kind = ITEMSIM_FACT_ASK_OPENED, .minute = 1, .item = 1, .ask = 1,
                        .ask_kind = ASKBOOK_START_THIS, .person = ITEMSIM_PERSON_ASKER, .paper = 1};
    itemsim_kit_reset();
    CHECK_EQ_U64(test, open_as(1, 0, STAGETABLE_SMALL, ITEMBOOK_FOREIGN), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&ask), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(2, 1, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_step(3, 10, STAGETABLE_REPAIR), ITEMSIM_E_UNAPPROVED);
}

static void t_nothing_is_built_before_critics_except_one_part(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, open_as(1, 0, STAGETABLE_FULL, ITEMBOOK_OWNER), ITEMSIM_OK);
    CHECK_EQ_U64(test, step_of(1, 10, STAGETABLE_BUILD, false), ITEMSIM_E_DESIGN_UNREAD);
    CHECK_EQ_U64(test, step_of(1, 10, STAGETABLE_BUILD, true), ITEMSIM_E_DESIGN_UNREAD);
    CHECK_EQ_U64(test, open_as(2, 1, STAGETABLE_PART, ITEMBOOK_OWNER), ITEMSIM_OK);
    CHECK_EQ_U64(test, open_as(3, 1, STAGETABLE_PART, ITEMBOOK_OWNER), ITEMSIM_OK);
    CHECK_EQ_U64(test, step_of(2, 11, STAGETABLE_BUILD, false), ITEMSIM_E_DESIGN_UNREAD);
    CHECK_EQ_U64(test, step_of(2, 11, STAGETABLE_BUILD, true), ITEMSIM_OK);
    CHECK_EQ_U64(test, step_of(3, 12, STAGETABLE_BUILD, true), ITEMSIM_E_DESIGN_UNREAD);
    CHECK_EQ_U64(test, step_of(1, 13, STAGETABLE_CRITICS, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, end_step(1, 13, ITEMBOOK_FAULT_OF_THE_WORK), ITEMSIM_OK);
    CHECK_EQ_U64(test, step_of(3, 12, STAGETABLE_BUILD, false), ITEMSIM_E_DESIGN_UNREAD);
    CHECK_EQ_U64(test, itemsim_kit_critics(1, 14), ITEMSIM_OK);
    CHECK_EQ_U64(test, step_of(3, 12, STAGETABLE_BUILD, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, step_of(1, 15, STAGETABLE_BUILD, false), ITEMSIM_E_NOT_READY);
}

static void t_a_person_is_named_only_when_one_is_waited_for(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_end_of(&itemsim_kit_runner.state, 1), ITEMSIM_END_STILL_OPEN);
    CHECK_EQ_U64(test, itemsim_kit_ask(1, 1, ASKBOOK_CHOOSE), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_end_of(&itemsim_kit_runner.state, 1), ITEMSIM_END_WAITING_PERSON);
    CHECK_EQ_U64(test, itemsim_kit_answer(2, 1, ASKBOOK_SEND_BACK), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_end_of(&itemsim_kit_runner.state, 1), ITEMSIM_END_STILL_OPEN);
    CHECK_EQ_U64(test, close_as(1, ITEMBOOK_REPLACED), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_end_of(&itemsim_kit_runner.state, 1), ITEMSIM_END_REPLACED);
}

static void t_the_standing_yes_settles_only_while_it_holds(ctest_t *test) {
    const askbook *asks = &itemsim_kit_runner.state.asks;
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_run_case(&itemsim_kit_runner, itemsim_case_of(26)).error, ITEMSIM_OK);
    CHECK_EQ_U64(test, asks->count, 2);
    CHECK_EQ_U64(test, asks->asks[0].settled.how, ASKBOOK_BY_STANDING_YES);
    CHECK_EQ_U64(test, asks->asks[1].settled.how, ASKBOOK_STANDS_OPEN);
}

static itemsim_error standing(itemsim_fact_kind kind, uint32_t person) {
    itemsim_fact fact = {.kind = kind, .minute = 1, .item = 1, .grant = 1, .ask_kind = ASKBOOK_CHOOSE,
                         .value = 60, .extra = 9, .person = person};
    return itemsim_kit_apply(&fact);
}

static void t_only_an_owner_gives_a_standing_yes_and_ends_it(ctest_t *test) {
    const askbook *asks = &itemsim_kit_runner.state.asks;
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, standing(ITEMSIM_FACT_ASK_GRANT_GIVEN, ITEMSIM_PERSON_OUTSIDE), ITEMSIM_E_ASK_REFUSED);
    CHECK_EQ_U64(test, standing(ITEMSIM_FACT_ASK_GRANT_GIVEN, ITEMSIM_PERSON_ASKER), ITEMSIM_E_ASK_REFUSED);
    CHECK_EQ_U64(test, itemsim_kit_ask(2, 1, ASKBOOK_CHOOSE), ITEMSIM_OK);
    CHECK_EQ_U64(test, asks->asks[0].settled.how, ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, standing(ITEMSIM_FACT_ASK_GRANT_GIVEN, ITEMSIM_PERSON_OWNER), ITEMSIM_OK);
    CHECK_EQ_U64(test, standing(ITEMSIM_FACT_ASK_GRANT_ENDED, ITEMSIM_PERSON_OUTSIDE), ITEMSIM_E_ASK_REFUSED);
    CHECK_EQ_U64(test, itemsim_kit_ask(3, 2, ASKBOOK_CHOOSE), ITEMSIM_OK);
    CHECK_EQ_U64(test, asks->asks[1].settled.how, ASKBOOK_BY_STANDING_YES);
    CHECK_EQ_U64(test, standing(ITEMSIM_FACT_ASK_GRANT_ENDED, ITEMSIM_PERSON_OWNER), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(4, 3, ASKBOOK_CHOOSE), ITEMSIM_OK);
    CHECK_EQ_U64(test, asks->asks[2].settled.how, ASKBOOK_STANDS_OPEN);
}

static void t_changed_examples_are_not_asked_at_the_approval(ctest_t *test) {
    static const itemsim_fact results = {.kind = ITEMSIM_FACT_PAPER_CHECKED, .minute = 1, .item = 1,
                                         .flag_first = true, .place = 1, .role = 1};
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(1, 1, ASKBOOK_CONFIRM_EXAMPLES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_answer(1, 1, ASKBOOK_YES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&results), ITEMSIM_OK);
    walk(test, 8);
    CHECK_EQ_U64(test, itemsim_kit_ask(2, 2, ASKBOOK_CONFIRM_EXAMPLES), ITEMSIM_E_APPROVAL_MISSING_EX);
    CHECK_EQ_U64(test, itemsim_kit_do(ITEMSIM_FACT_ITEM_UNDONE, 3), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(4, 2, ASKBOOK_CONFIRM_EXAMPLES), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_OK);
}

static void t_a_held_test_is_recorded_and_stops_nothing(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_do(ITEMSIM_FACT_ITEM_HELD, 1), ITEMSIM_OK);
    CHECK(test, first()->held_active);
    CHECK_EQ_U64(test, itemsim_kit_step(2, 10, STAGETABLE_REPAIR), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_do(ITEMSIM_FACT_ITEM_HOLD_ENDED, 3), ITEMSIM_OK);
    CHECK(test, !first()->held_active);
    CHECK_EQ_U64(test, itemsim_kit_runner.state.holds_seen, 1);
}

static void t_silent_examples_need_a_result_before_the_approval(ctest_t *test) {
    static const itemsim_fact late = {.kind = ITEMSIM_FACT_ASK_OVERRULED, .minute = 1500, .item = 1, .ask = 1,
                         .ask_answer = ASKBOOK_YES, .person = ITEMSIM_PERSON_ASKER};
    static const itemsim_fact silent = {.kind = ITEMSIM_FACT_ASK_SETTLED, .minute = 1441, .item = 1, .ask = 1};
    static const itemsim_fact results = {.kind = ITEMSIM_FACT_PAPER_CHECKED, .minute = 1443, .item = 1,
                            .flag_first = true, .place = 1, .role = 1};
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_ask(1, 1, ASKBOOK_CONFIRM_EXAMPLES), ITEMSIM_OK);
    walk(test, 7);
    CHECK_EQ_U64(test, itemsim_kit_move(2, STAGETABLE_APPROVAL), ITEMSIM_E_APPROVAL_MISSING_EX);
    CHECK_EQ_U64(test, itemsim_kit_apply(&silent), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_move(1442, STAGETABLE_APPROVAL), ITEMSIM_E_APPROVAL_MISSING_EX);
    CHECK_EQ_U64(test, itemsim_kit_apply(&results), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_move(1444, STAGETABLE_APPROVAL), ITEMSIM_OK);
    CHECK(test, !first()->examples_confirmed);
    CHECK_EQ_U64(test, itemsim_kit_apply(&late), ITEMSIM_OK);
    CHECK(test, first()->examples_confirmed);
    CHECK_EQ_U64(test, itemsim_check_invariants(&itemsim_kit_runner.state), ITEMSIM_OK);
}

static void t_a_stopped_step_frees_its_place_and_costs_no_try(ctest_t *test) {
    itemsim_fact stop = {.kind = ITEMSIM_FACT_ITEM_STEP_STOPPED, .minute = 1, .item = 1,
                         .step_costs = ITEMBOOK_FAULT_OF_THE_WORK};
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, false), ITEMSIM_OK);
    for (uint64_t step = 10; step < 14; step++) {
        CHECK_EQ_U64(test, itemsim_kit_step(1, step, STAGETABLE_REPAIR), ITEMSIM_OK);
        CHECK_EQ_U64(test, itemsim_kit_step(1, step + 10, STAGETABLE_REPAIR), ITEMSIM_E_DOUBLE_STEP);
        stop.step = step;
        CHECK_EQ_U64(test, itemsim_kit_apply(&stop), ITEMSIM_OK);
    }
    CHECK_EQ_U64(test, itemsim_kit_apply(&stop), ITEMSIM_E_BOOK_REFUSED);
}

static void t_the_last_folder_can_be_held_and_none_after_it(ctest_t *test) {
    itemsim_fact take = {.kind = ITEMSIM_FACT_ITEM_FOLDERS, .minute = 1, .item = 1,
                         .folder_slot = ITEMSIM_FOLDER_SLOTS - 1, .flag_first = true};
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&take), ITEMSIM_OK);
    take.folder_slot = ITEMSIM_FOLDER_SLOTS;
    CHECK(test, itemsim_kit_apply(&take) != ITEMSIM_OK);
}

static void t_unknown_words_in_marks_and_reports_are_refused(ctest_t *test) {
    itemsim_fact mark = {.kind = ITEMSIM_FACT_PAPER_MARKED, .item = 1, .screen_size = ITEMSIM_SCREEN_DESKTOP,
                         .theme = ITEMSIM_THEME_DARK + 1};
    itemsim_fact report = {.kind = ITEMSIM_FACT_ITEM_COUNTED, .item = 1, .report_kind = ITEMSIM_REPORT_NOTE + 1};
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 1, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&mark), ITEMSIM_E_BAD_FACT);
    mark.theme = ITEMSIM_THEME_DARK;
    CHECK_EQ_U64(test, itemsim_kit_apply(&mark), ITEMSIM_OK);
    mark.screen_size = ITEMSIM_SCREEN_DESKTOP + 1;
    CHECK_EQ_U64(test, itemsim_kit_apply(&mark), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, itemsim_kit_apply(&report), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, itemsim_kit_do(ITEMSIM_FACT_ITEM_COUNTED, 1), ITEMSIM_E_BAD_FACT);
    report.report_kind = ITEMSIM_REPORT_NOTE;
    CHECK_EQ_U64(test, itemsim_kit_apply(&report), ITEMSIM_OK);
}

CTEST_SUITE("itemsim_start",
            {"an_item_opens_only_at_the_first_stage_of_a_known_table", t_an_item_opens_only_at_the_first_stage_of_a_known_table},
            {"a_landed_small_item_does_not_grow", t_a_landed_small_item_does_not_grow},
            {"a_step_without_a_stage_works_at_the_stage_of_its_item", t_a_step_without_a_stage_works_at_the_stage_of_its_item},
            {"the_day_of_the_mockups_starts_anew", t_the_day_of_the_mockups_starts_anew},
            {"a_foreign_item_waits_for_the_yes_of_an_owner", t_a_foreign_item_waits_for_the_yes_of_an_owner},
            {"a_yes_of_somebody_else_starts_nothing_foreign", t_a_yes_of_somebody_else_starts_nothing_foreign},
            {"nothing_is_built_before_critics_except_one_part", t_nothing_is_built_before_critics_except_one_part},
            {"a_person_is_named_only_when_one_is_waited_for", t_a_person_is_named_only_when_one_is_waited_for},
            {"the_standing_yes_settles_only_while_it_holds", t_the_standing_yes_settles_only_while_it_holds},
            {"only_an_owner_gives_a_standing_yes_and_ends_it", t_only_an_owner_gives_a_standing_yes_and_ends_it},
            {"changed_examples_are_not_asked_at_the_approval", t_changed_examples_are_not_asked_at_the_approval},
            {"a_held_test_is_recorded_and_stops_nothing", t_a_held_test_is_recorded_and_stops_nothing},
            {"silent_examples_need_a_result_before_the_approval", t_silent_examples_need_a_result_before_the_approval},
            {"a_stopped_step_frees_its_place_and_costs_no_try", t_a_stopped_step_frees_its_place_and_costs_no_try},
            {"the_last_folder_can_be_held_and_none_after_it", t_the_last_folder_can_be_held_and_none_after_it},
            {"unknown_words_in_marks_and_reports_are_refused", t_unknown_words_in_marks_and_reports_are_refused})
