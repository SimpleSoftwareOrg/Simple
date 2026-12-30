#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/hands/tests/hands_kit.h"

static uint64_t want(uint32_t change) {
    return hands_kit_want(&(hands_kit_wish){.first = change, .count = 1, .what = LANDING_FIT_TREES});
}

static uint8_t state_of(uint64_t order) {
    const hands_order *row = hands_kit_order(order);
    return row == NULL ? HANDS_FREE : row->state;
}

static bool waits(uint32_t change, uint32_t project, uint64_t *order) {
    if (!hands_kit_offer(change, project)) return false;
    *order = want(change);
    return state_of(*order) == HANDS_IS_WRITTEN;
}

static uint64_t fit_not_known(void) {
    landing_fitted event;
    bool found = hands_kit_out(HANDS_BIND_FITTED, 0, &event, sizeof event) && event.result == LANDING_FITTED_NOT_KNOWN;
    return found ? event.wanted : 0;
}

static void t_sixteen_fits_at_a_time(ctest_t *test) {
    uint64_t order = 0;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    for (uint32_t change = 1; change <= HANDS_FITS; change++) CHECK(test, waits(change, 1, &order));
    CHECK_EQ_U64(test, hands_kit_offer(HANDS_FITS + 1, 1), true);
    order = want(HANDS_FITS + 1);
    CHECK_EQ_U64(test, state_of(order), HANDS_FREE);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_BLOB_CLOSE), 0);
    CHECK_EQ_U64(test, hands_kit_book()->desk.wake_s, 1);
    CHECK_EQ_U64(test, hands_kit_tick(1), true);
    CHECK_EQ_U64(test, fit_not_known(), order);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_FITTED), 1);
    CHECK_EQ_U64(test, state_of(order), HANDS_FREE);
}

static void t_no_free_row(ctest_t *test) {
    landing_said said;
    uint64_t order = 0;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_ready_to_move(), true);
    for (uint32_t index = 0; index < HANDS_FITS; index++) CHECK_EQ_U64(test, state_of(want(1)), HANDS_IS_WRITTEN);
    for (uint32_t index = HANDS_FITS; index < HANDS_ORDERS; index++) CHECK_EQ_U64(test, state_of(hands_kit_two_open()), HANDS_IS_WRITTEN);
    order = hands_kit_two_open();
    CHECK_EQ_U64(test, state_of(order), HANDS_FREE);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_SAID, 0, &said, sizeof said), true);
    CHECK_EQ_U64(test, said.order, order);
    CHECK_EQ_U64(test, said.result, LANDING_SAID_NOT_DONE);
    CHECK_EQ_U64(test, said.attempt, 3);
    CHECK_EQ_U64(test, said.project, 1);
}

static void t_a_project_without_settings(ctest_t *test) {
    CHECK(test, hands_kit_open() && hands_kit_offer(1, 4));
    uint64_t order = want(1);
    CHECK(test, state_of(order) == HANDS_IS_NEW && hands_kit_tick(1) && fit_not_known() == order);
}

static void t_a_version_nobody_offered(ctest_t *test) {
    CHECK(test, hands_kit_open());
    uint64_t order = want(9);
    CHECK(test, state_of(order) == HANDS_IS_NEW && hands_kit_tick(1) && fit_not_known() == order);
}

static void t_changes_of_two_projects(ctest_t *test) {
    CHECK(test, hands_kit_open() && hands_kit_offer(1, 1) && hands_kit_offer(2, 2));
    uint64_t order = hands_kit_want(&(hands_kit_wish){.first = 1, .count = 2, .what = LANDING_FIT_TREES});
    CHECK(test, state_of(order) == HANDS_IS_NEW && hands_kit_tick(1) && fit_not_known() == order);
}

static void t_one_program_for_each_project(ctest_t *test) {
    uint64_t orders[4];
    CHECK_EQ_U64(test, hands_kit_open(), true);
    for (uint32_t index = 0; index < 4; index++) {
        CHECK_EQ_U64(test, waits(index + 1, index == 3 ? 2 : 1, &orders[index]), true);
        CHECK_EQ_U64(test, hands_kit_store(orders[index], IO_STORED_OK), true);
    }
    CHECK_EQ_U64(test, state_of(orders[0]), HANDS_RUNS);
    CHECK_EQ_U64(test, state_of(orders[1]), HANDS_WAITS);
    CHECK_EQ_U64(test, state_of(orders[2]), HANDS_WAITS);
    CHECK_EQ_U64(test, state_of(orders[3]), HANDS_RUNS);
    CHECK_EQ_U64(test, hands_kit_answers(orders[0], hands_kit_fits(orders[0])), true);
    CHECK_EQ_U64(test, state_of(orders[0]), HANDS_FREE);
    CHECK_EQ_U64(test, state_of(orders[1]), HANDS_RUNS);
    CHECK_EQ_U64(test, state_of(orders[2]), HANDS_WAITS);
}

static void t_a_move_goes_first(ctest_t *test) {
    uint64_t first = 0;
    uint64_t second = 0;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_ready_to_move(), true);
    CHECK_EQ_U64(test, waits(5, 1, &first), true);
    CHECK_EQ_U64(test, hands_kit_store(first, IO_STORED_OK), true);
    CHECK_EQ_U64(test, waits(6, 1, &second), true);
    CHECK_EQ_U64(test, hands_kit_store(second, IO_STORED_OK), true);
    CHECK_EQ_U64(test, state_of(second), HANDS_WAITS);
    uint64_t move = hands_kit_two_open();
    CHECK_EQ_U64(test, hands_kit_store(move, IO_STORED_OK), true);
    CHECK_EQ_U64(test, state_of(move), HANDS_WAITS);
    CHECK_EQ_U64(test, hands_kit_answers(first, hands_kit_fits(first)), true);
    CHECK_EQ_U64(test, state_of(move), HANDS_RUNS);
    CHECK_EQ_U64(test, state_of(second), HANDS_WAITS);
}

static void t_a_text_that_was_not_stored(ctest_t *test) {
    uint64_t order = 0;
    CHECK(test, hands_kit_open() && waits(1, 1, &order));
    CHECK(test, hands_kit_store(order, IO_STORED_OK + 1) && state_of(order) == HANDS_IS_NEW);
    CHECK(test, hands_kit_count(HANDS_BIND_START_WANTED) == 0 && hands_kit_tick(1) && fit_not_known() == order);
}

static void t_the_blob_of_somebody_else(ctest_t *test) {
    uint64_t order = 0;
    CHECK(test, hands_kit_open() && waits(1, 1, &order));
    io_blob_stored event = {.stream = order + 1, .bytes = hands_kit_text().len, .system = 1,
                            .source = IO_SOURCE_PARTS, .outcome = IO_STORED_OK, .hash = {1}};
    CHECK(test, hands_kit_step(HANDS_BIND_BLOB_STORED, &event, sizeof event) == EVTEST_OK && state_of(order) == HANDS_IS_WRITTEN);
    event.stream = order;
    event.bytes--;
    CHECK(test, hands_kit_step(HANDS_BIND_BLOB_STORED, &event, sizeof event) == EVTEST_OK && state_of(order) == HANDS_IS_NEW);
}

static void t_a_start_while_it_is_written(ctest_t *test) {
    uint64_t order = 0;
    CHECK(test, hands_kit_open() && waits(1, 1, &order) && hands_kit_start(2) && state_of(order) == HANDS_IS_NEW);
    CHECK(test, hands_kit_tick(1) && fit_not_known() == order);
}

static void t_two_ends_at_a_tick(ctest_t *test) {
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_offer(1, 1), true);
    for (uint32_t index = 0; index <= HANDS_ENDS_MOST; index++) CHECK_EQ_U64(test, state_of(want(1)), HANDS_IS_WRITTEN);
    CHECK_EQ_U64(test, hands_kit_start(2) && hands_kit_tick(1), true);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_FITTED), HANDS_ENDS_MOST);
    CHECK_EQ_U64(test, hands_kit_book()->desk.wake_s, 1);
    CHECK_EQ_U64(test, hands_kit_tick(1) && hands_kit_count(HANDS_BIND_FITTED) == 1, true);
}

static void t_a_start_while_it_waits(ctest_t *test) {
    uint64_t first = 0;
    uint64_t second = 0;
    proc_start_wanted event;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_fit_runs(1, &first), true);
    CHECK_EQ_U64(test, waits(2, 1, &second), true);
    CHECK_EQ_U64(test, hands_kit_store(second, IO_STORED_OK), true);
    CHECK_EQ_U64(test, state_of(second), HANDS_WAITS);
    CHECK_EQ_U64(test, hands_kit_start(2) && hands_kit_book()->desk.wake_s == 1 && hands_kit_tick(1), true);
    CHECK_EQ_U64(test, state_of(first), HANDS_FREE);
    CHECK_EQ_U64(test, state_of(second), HANDS_RUNS);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_START_WANTED, 0, &event, sizeof event), true);
    CHECK_EQ_U64(test, event.corr_id, second);
    CHECK_EQ_U64(test, event.starts, 2);
}

static void t_a_start_while_it_runs(ctest_t *test) {
    landing_run_over over;
    uint64_t order = 0;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_move_runs(&order), true);
    CHECK_EQ_U64(test, hands_kit_prints(order, hands_kit_lands(order)), true);
    CHECK_EQ_U64(test, hands_kit_start(2) && hands_kit_count(HANDS_BIND_RUN_OVER) == 0 && hands_kit_tick(1), true);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_RUN_OVER, 0, &over, sizeof over), true);
    CHECK_EQ_U64(test, over.how, LANDING_RUN_NOT_KNOWN);
    CHECK_EQ_U64(test, over.cut, 1);
    CHECK_EQ_U64(test, state_of(order), HANDS_WAITS);
    CHECK_EQ_U64(test, hands_kit_order(order)->tries, 2);
    CHECK_EQ_U64(test, hands_kit_tick(HANDS_WAIT_LEAST_S), true);
    CHECK_EQ_U64(test, state_of(order), HANDS_RUNS);
    CHECK_EQ_U64(test, hands_kit_answers(order, hands_kit_lands(order)), true);
    CHECK_EQ_U64(test, state_of(order), HANDS_FREE);
    CHECK_EQ_U64(test, hands_kit_folds_again(), true);
}

static void t_a_change_that_left(ctest_t *test) {
    CHECK(test, hands_kit_open() && hands_kit_offer_of(1, 2, 1));
    landing_left event = {.change = 1, .version = 1, .project = 1, .why = LANDING_LEFT_WITHDRAWN, .id_bytes = HANDS_KIT_ID_BYTES};
    CHECK(test, hands_kit_step(HANDS_BIND_LEFT, &event, sizeof event) == EVTEST_OK && hands_change_of(hands_kit_book(), 1) != NULL);
    event.version = 2;
    CHECK(test, hands_kit_step(HANDS_BIND_LEFT, &event, sizeof event) == EVTEST_OK && hands_change_of(hands_kit_book(), 1) == NULL);
}

static void t_the_oldest_change_makes_room(ctest_t *test) {
    CHECK(test, hands_kit_open());
    for (uint32_t change = 1; change <= HANDS_CHANGES + 1; change++) CHECK(test, hands_kit_offer(change, 1));
    CHECK(test, hands_change_of(hands_kit_book(), 1) == NULL && hands_change_of(hands_kit_book(), 2) != NULL);
    CHECK(test, hands_change_of(hands_kit_book(), HANDS_CHANGES + 1) != NULL);
}

static void t_the_oldest_question_makes_room(ctest_t *test) {
    uint32_t found = 0;
    CHECK(test, hands_kit_open());
    for (uint32_t build = 1; build <= HANDS_QUESTIONS + 1; build++) CHECK(test, hands_kit_ask(1, build));
    for (uint32_t index = 0; index < HANDS_QUESTIONS; index++) {
        const hands_question *row = &hands_kit_book()->questions[index];
        if (hands_question_of(hands_kit_book(), row->build) == row && row->build != 1) found++;
    }
    CHECK_EQ_U64(test, found, HANDS_QUESTIONS);
}

static void t_a_quiet_project_keeps_its_question(ctest_t *test) {
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ask(2, 1), true);
    for (uint32_t build = 2; build <= HANDS_QUESTIONS * 2; build++) CHECK_EQ_U64(test, hands_kit_ask(1, build), true);
    CHECK_EQ_U64(test, hands_question_of(hands_kit_book(), 1) != NULL, true);
    CHECK_EQ_U64(test, hands_question_of(hands_kit_book(), HANDS_QUESTIONS * 2) != NULL, true);
}

static void t_each_late_fit_gets_one_answer(ctest_t *test) {
    static uint64_t orders[HANDS_LATE];
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_offer(1, 1), true);
    for (uint32_t index = 0; index < HANDS_FITS; index++) CHECK_EQ_U64(test, state_of(want(1)), HANDS_IS_WRITTEN);
    for (uint32_t index = 0; index < HANDS_LATE; index++) orders[index] = want(1);
    for (uint32_t index = 0; index < HANDS_LATE; index++) {
        landing_fitted event;
        if (index % HANDS_ENDS_MOST == 0) CHECK_EQ_U64(test, hands_kit_tick(1), true);
        CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_FITTED), HANDS_ENDS_MOST);
        CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_FITTED, index % HANDS_ENDS_MOST, &event, sizeof event), true);
        CHECK_EQ_U64(test, event.wanted, orders[index]);
        CHECK_EQ_U64(test, event.change, 1);
        CHECK_EQ_U64(test, event.result, LANDING_FITTED_NOT_KNOWN);
    }
    CHECK_EQ_U64(test, hands_kit_tick(1) && hands_kit_count(HANDS_BIND_FITTED) == 0, true);
}

static const landing_fitted *fitted_at(uint32_t which) {
    static landing_fitted event;
    (void)hands_kit_out(HANDS_BIND_FITTED, which, &event, sizeof event);
    return &event;
}

static void t_a_late_fit_says_what_it_was_about(ctest_t *test) {
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_offer(1, 1) && hands_kit_offer_of(2, 4, 1), true);
    for (uint32_t index = 0; index < HANDS_FITS; index++) CHECK_EQ_U64(test, state_of(want(1)), HANDS_IS_WRITTEN);
    uint64_t late = hands_kit_want(&(hands_kit_wish){.first = 2, .count = 1, .what = LANDING_FIT_TREES});
    uint64_t pair = hands_kit_want(&(hands_kit_wish){.first = 1, .count = 2, .what = LANDING_FIT_TREES});
    uint64_t undo = hands_kit_want(&(hands_kit_wish){.first = 1, .count = 0, .what = LANDING_FIT_UNDO});
    CHECK_EQ_U64(test, hands_kit_tick(1), true);
    CHECK_EQ_U64(test, fitted_at(0)->wanted, late);
    CHECK_EQ_U64(test, fitted_at(0)->change, 2);
    CHECK_EQ_U64(test, fitted_at(0)->version, 4);
    CHECK_EQ_U64(test, fitted_at(0)->takes_back, 0);
    CHECK_EQ_U64(test, fitted_at(1)->wanted, pair);
    CHECK_EQ_U64(test, fitted_at(1)->steps, 2);
    CHECK_EQ_U64(test, hands_kit_tick(1), true);
    CHECK_EQ_U64(test, fitted_at(0)->wanted, undo);
    CHECK_EQ_U64(test, fitted_at(0)->takes_back, 1);
}

static void t_late_fits_wait_for_overdue_orders(ctest_t *test) {
    CHECK_EQ_U64(test, hands_kit_open(), true);
    for (uint32_t index = 0; index < HANDS_FITS; index++) CHECK_EQ_U64(test, state_of(want(9)), HANDS_IS_NEW);
    uint64_t late = want(9);
    CHECK_EQ_U64(test, state_of(late), HANDS_FREE);
    CHECK_EQ_U64(test, hands_kit_book()->desk.late[0].order, late);
    for (uint32_t round = 0; round < HANDS_FITS / HANDS_ENDS_MOST; round++) {
        CHECK_EQ_U64(test, hands_kit_tick(1), true);
        CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_FITTED), HANDS_ENDS_MOST);
        CHECK_EQ_U64(test, hands_kit_book()->desk.late[0].order, late);
        CHECK_EQ_U64(test, hands_kit_book()->desk.wake_s, 1);
    }
    for (uint32_t index = 0; index < HANDS_ORDERS; index++) {
        CHECK_EQ_U64(test, hands_kit_book()->desk.orders[index].state, HANDS_FREE);
    }
    CHECK_EQ_U64(test, hands_kit_tick(1), true);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_FITTED), 1);
    CHECK_EQ_U64(test, fit_not_known(), late);
    CHECK_EQ_U64(test, hands_kit_book()->desk.late[0].order, 0);
    CHECK_EQ_U64(test, hands_kit_book()->desk.wake_s, 0);
    CHECK_EQ_U64(test, hands_kit_folds_again(), true);
}

static void t_a_text_from_another_source(ctest_t *test) {
    uint64_t order = 0;
    CHECK_EQ_U64(test, hands_kit_open() && waits(1, 1, &order), true);
    io_blob_stored event = {.stream = order, .bytes = hands_kit_text().len, .system = 1, .source = IO_SOURCE_DRIVER, .outcome = IO_STORED_OK};
    memset(event.hash, 5, sizeof event.hash);
    CHECK_EQ_U64(test, hands_kit_step(HANDS_BIND_BLOB_STORED, &event, sizeof event), EVTEST_OK);
    CHECK_EQ_U64(test, state_of(order), HANDS_IS_WRITTEN);
}

static void t_a_question_about_one_check_takes_no_room(ctest_t *test) {
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ask_check(1, 1), true);
    CHECK_EQ_U64(test, hands_question_of(hands_kit_book(), 1) == NULL, true);
}

static void t_a_question_for_a_list_takes_no_room(ctest_t *test) {
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ask(1, 1), true);
    for (uint32_t build = 2; build <= HANDS_QUESTIONS + 1; build++) CHECK_EQ_U64(test, hands_kit_ask_list(1, build), true);
    CHECK_EQ_U64(test, hands_question_of(hands_kit_book(), 1) != NULL, true);
    CHECK_EQ_U64(test, hands_question_of(hands_kit_book(), 2) == NULL, true);
}

CTEST_SUITE("hands_desk", {"sixteen_fits_at_a_time", t_sixteen_fits_at_a_time}, {"no_free_row", t_no_free_row},
            {"a_project_without_settings", t_a_project_without_settings}, {"a_version_nobody_offered", t_a_version_nobody_offered},
            {"changes_of_two_projects", t_changes_of_two_projects}, {"one_program_for_each_project", t_one_program_for_each_project},
            {"a_move_goes_first", t_a_move_goes_first}, {"a_text_that_was_not_stored", t_a_text_that_was_not_stored},
            {"the_blob_of_somebody_else", t_the_blob_of_somebody_else}, {"a_start_while_it_is_written", t_a_start_while_it_is_written},
            {"two_ends_at_a_tick", t_two_ends_at_a_tick},
            {"a_start_while_it_waits", t_a_start_while_it_waits}, {"a_start_between_the_end_and_the_record", t_a_start_while_it_runs},
            {"a_change_that_left", t_a_change_that_left}, {"the_oldest_change_makes_room", t_the_oldest_change_makes_room},
            {"the_oldest_question_makes_room", t_the_oldest_question_makes_room},
            {"each_late_fit_gets_one_answer", t_each_late_fit_gets_one_answer},
            {"a_late_fit_says_what_it_was_about", t_a_late_fit_says_what_it_was_about},
            {"late_fits_wait_for_overdue_orders", t_late_fits_wait_for_overdue_orders},
            {"a_text_from_another_source", t_a_text_from_another_source},
            {"a_question_about_one_check_takes_no_room", t_a_question_about_one_check_takes_no_room},
            {"a_quiet_project_keeps_its_question", t_a_quiet_project_keeps_its_question},
            {"a_question_for_a_list_takes_no_room", t_a_question_for_a_list_takes_no_room})
