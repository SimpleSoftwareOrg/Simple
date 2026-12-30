#include "ctest/ctest.h"
#include "lib/mod/landing/hands/tests/hands_kit.h"

static uint8_t state_of(uint64_t order) {
    const hands_order *row = hands_kit_order(order);
    return row == NULL ? HANDS_FREE : row->state;
}

static bool nobody_knows(uint64_t order) {
    proc_unknown event = {.run_id = hands_kit_order(order)->run_id, .request_seq = 1, .reason = 1};
    return hands_kit_step(HANDS_BIND_UNKNOWN, &event, sizeof event) == EVTEST_OK && hands_kit_order(order)->state == HANDS_WAITS;
}

static void t_a_text_without_an_answer(ctest_t *test) {
    landing_fitted event;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_offer(1, 1), true);
    uint64_t order = hands_kit_want(&(hands_kit_wish){.first = 1, .count = 1, .what = LANDING_FIT_TREES});
    CHECK_EQ_U64(test, hands_kit_tick(HANDS_WRITE_MOST_S - 1), true);
    CHECK_EQ_U64(test, state_of(order), HANDS_IS_WRITTEN);
    CHECK_EQ_U64(test, hands_kit_tick(1), true);
    CHECK_EQ_U64(test, state_of(order), HANDS_FREE);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_FITTED, 0, &event, sizeof event), true);
    CHECK_EQ_U64(test, event.wanted, order);
    CHECK_EQ_U64(test, event.result, LANDING_FITTED_NOT_KNOWN);
    CHECK_EQ_U64(test, hands_kit_store(order, IO_STORED_OK), true);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_START_WANTED), 0);
}

static bool still_runs(uint64_t order) {
    if (!hands_kit_tick(1) || state_of(order) != HANDS_RUNS || hands_kit_order(order)->tries != 1) return false;
    return hands_kit_count(HANDS_BIND_START_WANTED) == 0 && hands_kit_count(HANDS_BIND_RUN_OVER) == 0;
}

static uint32_t alarms_of(uint64_t order, uint32_t try) {
    landing_run_over event;
    uint32_t count = 0;
    for (uint32_t which = 0; hands_kit_out(HANDS_BIND_RUN_OVER, which, &event, sizeof event); which++) {
        if (event.order == order && event.how == LANDING_RUN_HANGS && event.try == try) count++;
    }
    return count;
}

static uint32_t alarms(uint64_t order) {
    return alarms_of(order, 1);
}

static void t_a_second_try_hangs_too(ctest_t *test) {
    uint64_t order = 0;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_move_runs(&order) && hands_kit_tick(1), true);
    CHECK_EQ_U64(test, hands_kit_tick(HANDS_HANGS_S) && alarms(order) == 1 && nobody_knows(order), true);
    CHECK_EQ_U64(test, hands_kit_tick(HANDS_WAIT_LEAST_S) && state_of(order) == HANDS_RUNS && hands_kit_tick(1), true);
    CHECK_EQ_U64(test, hands_kit_book()->desk.wake_s, HANDS_LOOK_S);
    CHECK_EQ_U64(test, hands_kit_tick(HANDS_HANGS_S - 1) && alarms_of(order, 2) == 0, true);
    CHECK_EQ_U64(test, hands_kit_tick(1) && alarms_of(order, 2) == 1, true);
}

static bool is_quiet_for_long(void) {
    for (uint32_t count = 0; count < 50; count++) {
        if (!hands_kit_tick(HANDS_LOOK_S) || hands_kit_count(HANDS_BIND_RUN_OVER) != 0 || hands_kit_count(HANDS_BIND_START_WANTED) != 0) return false;
    }
    return true;
}

static void t_a_run_whose_end_never_comes(ctest_t *test) {
    uint64_t order = 0;
    uint64_t other = 0;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_move_runs(&order) && hands_kit_offer(5, 2) && hands_kit_tick(1), true);
    CHECK_EQ_U64(test, hands_kit_book()->desk.wake_s, HANDS_LOOK_S);
    CHECK_EQ_U64(test, hands_kit_tick(HANDS_HANGS_S - 1) && alarms(order) == 0, true);
    CHECK_EQ_U64(test, hands_kit_tick(1) && alarms(order) == 1, true);
    CHECK_EQ_U64(test, hands_kit_book()->desk.wake_s, 0);
    CHECK_EQ_U64(test, is_quiet_for_long(), true);
    other = hands_kit_want(&(hands_kit_wish){.first = 5, .count = 1, .what = LANDING_FIT_TREES});
    CHECK_EQ_U64(test, hands_kit_store(other, IO_STORED_OK), true);
    CHECK_EQ_U64(test, state_of(other), HANDS_RUNS);
    CHECK_EQ_U64(test, state_of(order), HANDS_RUNS);
    CHECK_EQ_U64(test, hands_kit_answers(order, hands_kit_lands(order)), true);
    CHECK_EQ_U64(test, state_of(order), HANDS_FREE);
}

static void t_no_clock_ends_a_run(ctest_t *test) {
    static const int32_t jumps[] = {-3, HANDS_KIT_LONG_S, 1000000, -2000000, 0};
    uint64_t order = 0;
    uint64_t fit = 0;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_move_runs(&order) && hands_kit_offer(5, 1), true);
    fit = hands_kit_want(&(hands_kit_wish){.first = 5, .count = 1, .what = LANDING_FIT_TREES});
    CHECK_EQ_U64(test, hands_kit_store(fit, IO_STORED_OK), true);
    for (uint32_t index = 0; index < sizeof jumps / sizeof jumps[0]; index++) {
        hands_kit_clock(jumps[index]);
        CHECK_EQ_U64(test, still_runs(order), true);
    }
    hands_kit_clock_known(false);
    for (uint32_t count = 0; count < 5; count++) CHECK_EQ_U64(test, still_runs(order), true);
    CHECK_EQ_U64(test, state_of(fit), HANDS_WAITS);
}

static void t_a_new_start_ends_a_run_and_starts_one(ctest_t *test) {
    uint64_t order = 0;
    uint64_t fit = 0;
    proc_start_wanted event;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_fit_runs(5, &fit) && hands_kit_ready_to_move(), true);
    order = hands_kit_two_open();
    CHECK_EQ_U64(test, hands_kit_store(order, IO_STORED_OK) && state_of(order) == HANDS_WAITS, true);
    CHECK_EQ_U64(test, hands_kit_start(2) && hands_kit_tick(1), true);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_START_WANTED), 1);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_START_WANTED, 0, &event, sizeof event), true);
    CHECK_EQ_U64(test, event.corr_id, order);
}

static bool second_project_waits(uint64_t *order) {
    hands_kit_yes_row yes = {.change = 3, .run = HANDS_KIT_READER, .kind = LANDING_AGREES_READ, .result = LANDING_RESULT_TAKEN};
    if (!hands_kit_offer(3, 2) || !hands_kit_ask(2, 9) || !hands_kit_yes(&yes)) return false;
    *order = hands_kit_opens(&(hands_kit_open_row){.first = 3, .count = 1, .build = 9, .project = 2});
    return hands_kit_store(*order, IO_STORED_OK) && nobody_knows(*order);
}

static void t_a_project_that_lost_its_settings_stops_nobody(ctest_t *test) {
    uint64_t first = 0;
    uint64_t second = 0;
    landing_said said;
    proc_start_wanted event;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_move_runs(&first) && nobody_knows(first), true);
    CHECK_EQ_U64(test, second_project_waits(&second), true);
    CHECK_EQ_U64(test, hands_kit_start_without(2, 1) && hands_kit_tick(HANDS_WAIT_LEAST_S), true);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_START_WANTED, 0, &event, sizeof event), true);
    CHECK_EQ_U64(test, event.corr_id, second);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_SAID, 0, &said, sizeof said), true);
    CHECK_EQ_U64(test, said.order, first);
    CHECK_EQ_U64(test, said.result, LANDING_SAID_NOT_KNOWN);
    CHECK_EQ_U64(test, state_of(first), HANDS_WAITS);
    CHECK(test, hands_kit_book()->desk.wake_s > 1);
}

static void t_a_move_that_never_ran_and_lost_its_settings(ctest_t *test) {
    uint64_t order = 0;
    uint64_t fit = 0;
    landing_said said;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_fit_runs(5, &fit) && hands_kit_ready_to_move(), true);
    order = hands_kit_two_open();
    CHECK_EQ_U64(test, hands_kit_store(order, IO_STORED_OK) && hands_kit_start_without(2, 1) && hands_kit_tick(1), true);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_SAID, 0, &said, sizeof said), true);
    CHECK_EQ_U64(test, said.result, LANDING_SAID_NOT_DONE);
    CHECK_EQ_U64(test, state_of(order), HANDS_FREE);
}

static bool fit_of(uint32_t change, uint32_t project, uint64_t *order) {
    if (!hands_kit_offer(change, project)) return false;
    *order = hands_kit_want(&(hands_kit_wish){.first = change, .count = 1, .what = LANDING_FIT_TREES});
    return hands_kit_store(*order, IO_STORED_OK) && state_of(*order) == HANDS_RUNS;
}

static bool is_told_in_this_step(uint64_t order) {
    landing_fitted event;
    for (uint32_t which = 0; hands_kit_out(HANDS_BIND_FITTED, which, &event, sizeof event); which++) {
        if (event.wanted == order) return true;
    }
    return false;
}

static bool is_told_soon(uint64_t order) {
    for (uint32_t count = 0; count < 5; count++) {
        if (!hands_kit_tick(1)) return false;
        if (is_told_in_this_step(order)) return true;
    }
    return false;
}

static void t_moves_without_settings_take_no_other_end(ctest_t *test) {
    uint64_t first = 0;
    uint64_t fit = 0;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_move_runs(&first) && nobody_knows(first), true);
    uint64_t second = hands_kit_two_open();
    CHECK_EQ_U64(test, hands_kit_store(second, IO_STORED_OK) && state_of(second) == HANDS_RUNS && nobody_knows(second), true);
    CHECK_EQ_U64(test, fit_of(5, 2, &fit), true);
    hands_kit_clock_known(false);
    CHECK_EQ_U64(test, hands_kit_start_without(2, 1) && is_told_soon(fit), true);
    CHECK_EQ_U64(test, state_of(fit), HANDS_FREE);
}

static bool another_move_waits(void) {
    uint64_t order = hands_kit_two_open();
    return hands_kit_store(order, IO_STORED_OK) && state_of(order) == HANDS_RUNS && nobody_knows(order);
}

static void t_two_moves_without_settings_end_at_a_tick(ctest_t *test) {
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move(), true);
    CHECK_EQ_U64(test, another_move_waits() && another_move_waits() && another_move_waits(), true);
    CHECK_EQ_U64(test, hands_kit_start_without(2, 1) && hands_kit_tick(HANDS_WAIT_LEAST_S), true);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_SAID), HANDS_ENDS_MOST);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_START_WANTED), 0);
    CHECK_EQ_U64(test, hands_kit_tick(1) && hands_kit_count(HANDS_BIND_SAID) == 1, true);
}

static void t_two_runs_end_at_a_tick(ctest_t *test) {
    uint64_t orders[3] = {0, 0, 0};
    CHECK_EQ_U64(test, hands_kit_open(), true);
    for (uint32_t index = 0; index < 3; index++) CHECK_EQ_U64(test, fit_of(5 + index, 1 + index, &orders[index]), true);
    CHECK_EQ_U64(test, hands_kit_start(2) && hands_kit_count(HANDS_BIND_RUN_OVER) == 0, true);
    CHECK_EQ_U64(test, hands_kit_tick(1) && hands_kit_count(HANDS_BIND_RUN_OVER) == HANDS_ENDS_MOST, true);
    CHECK_EQ_U64(test, hands_kit_tick(1) && hands_kit_count(HANDS_BIND_RUN_OVER) == 1, true);
    CHECK_EQ_U64(test, hands_kit_tick(1) && hands_kit_count(HANDS_BIND_RUN_OVER) == 0, true);
    for (uint32_t index = 0; index < 3; index++) CHECK_EQ_U64(test, state_of(orders[index]), HANDS_FREE);
}

static void t_who_has_no_settings_comes_last(ctest_t *test) {
    uint64_t move = 0;
    uint64_t fit = 0;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_move_runs(&move) && nobody_knows(move), true);
    CHECK_EQ_U64(test, fit_of(5, 2, &fit) && fit_of(6, 3, &fit) && hands_kit_start_without(2, 1), true);
    CHECK_EQ_U64(test, hands_kit_tick(HANDS_WAIT_LEAST_S) && hands_kit_count(HANDS_BIND_RUN_OVER) == HANDS_ENDS_MOST, true);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_SAID), 0);
    CHECK_EQ_U64(test, hands_kit_tick(1) && hands_kit_count(HANDS_BIND_SAID) == 1, true);
}

static void t_the_wait_grows(ctest_t *test) {
    static const uint32_t waits[] = {10, 20, 40, 80, 160, 320, 600, 600, 600};
    uint64_t order = 0;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_move_runs(&order), true);
    for (uint32_t index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        CHECK_EQ_U64(test, nobody_knows(order), true);
        CHECK_EQ_U64(test, hands_kit_tick(waits[index] - 1), true);
        CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_START_WANTED), 0);
        CHECK_EQ_U64(test, state_of(order), HANDS_WAITS);
        CHECK_EQ_U64(test, hands_kit_tick(1), true);
        CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_START_WANTED), 1);
        CHECK_EQ_U64(test, state_of(order), HANDS_RUNS);
    }
}

static void t_a_fit_goes_on_while_a_move_waits(ctest_t *test) {
    uint64_t order = 0;
    uint64_t fit = 0;
    CHECK(test, hands_kit_open() && hands_kit_move_runs(&order) && nobody_knows(order));
    CHECK(test, hands_kit_fit_runs(5, &fit) && hands_kit_tick(HANDS_WAIT_LEAST_S) && state_of(order) == HANDS_WAITS);
    CHECK(test, hands_kit_answers(fit, hands_kit_fits(fit)) && state_of(order) == HANDS_RUNS);
}

static void t_an_empty_desk_wakes_nobody(ctest_t *test) {
    uint64_t order = 0;
    CHECK(test, hands_kit_open() && hands_kit_book()->desk.wake_s == 0 && hands_kit_fit_runs(1, &order));
    CHECK(test, hands_kit_answers(order, hands_kit_fits(order)) && hands_kit_tick(HANDS_KIT_LONG_S));
    CHECK(test, hands_kit_book()->desk.wake_s == 0 && hands_kit_count(HANDS_BIND_RUN_OVER) == 0);
}

static void t_who_waits_behind_a_run_wakes_nobody(ctest_t *test) {
    uint64_t first = 0;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_fit_runs(1, &first) && hands_kit_offer(2, 1), true);
    uint64_t second = hands_kit_want(&(hands_kit_wish){.first = 2, .count = 1, .what = LANDING_FIT_TREES});
    CHECK_EQ_U64(test, hands_kit_store(second, IO_STORED_OK) && hands_kit_tick(1), true);
    CHECK_EQ_U64(test, state_of(second), HANDS_WAITS);
    CHECK_EQ_U64(test, hands_kit_book()->desk.wake_s, HANDS_LOOK_S);
}

static void t_four_starts_at_a_tick(ctest_t *test) {
    uint64_t orders[2];
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_fit_runs(1, &orders[0]), true);
    CHECK_EQ_U64(test, hands_kit_offer(2, 2), true);
    orders[1] = hands_kit_want(&(hands_kit_wish){.first = 2, .count = 1, .what = LANDING_FIT_TREES});
    CHECK_EQ_U64(test, hands_kit_store(orders[1], IO_STORED_OK), true);
    for (uint32_t change = 3; change <= 4; change++) {
        CHECK_EQ_U64(test, hands_kit_offer(change, change - 2), true);
        uint64_t order = hands_kit_want(&(hands_kit_wish){.first = change, .count = 1, .what = LANDING_FIT_TREES});
        CHECK_EQ_U64(test, hands_kit_store(order, IO_STORED_OK), true);
        CHECK_EQ_U64(test, state_of(order), HANDS_WAITS);
    }
    CHECK_EQ_U64(test, hands_kit_start(2) && hands_kit_tick(1), true);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_RUN_OVER), 2);
    CHECK_EQ_U64(test, hands_kit_book()->desk.orders[2].state, HANDS_RUNS);
    CHECK_EQ_U64(test, hands_kit_book()->desk.orders[3].state, HANDS_RUNS);
}

CTEST_SUITE("hands_clock", {"a_text_without_an_answer", t_a_text_without_an_answer}, {"no_clock_ends_a_run", t_no_clock_ends_a_run},
            {"a_second_try_hangs_too", t_a_second_try_hangs_too},
            {"a_run_whose_end_never_comes", t_a_run_whose_end_never_comes},
            {"a_new_start_ends_a_run_and_starts_one", t_a_new_start_ends_a_run_and_starts_one},
            {"a_project_that_lost_its_settings_stops_nobody", t_a_project_that_lost_its_settings_stops_nobody},
            {"a_move_that_never_ran_and_lost_its_settings", t_a_move_that_never_ran_and_lost_its_settings},
            {"moves_without_settings_take_no_other_end", t_moves_without_settings_take_no_other_end},
            {"two_moves_without_settings_end_at_a_tick", t_two_moves_without_settings_end_at_a_tick},
            {"two_runs_end_at_a_tick", t_two_runs_end_at_a_tick},
            {"who_has_no_settings_comes_last", t_who_has_no_settings_comes_last},
            {"the_wait_grows", t_the_wait_grows}, {"a_fit_goes_on_while_a_move_waits", t_a_fit_goes_on_while_a_move_waits},
            {"an_empty_desk_wakes_nobody", t_an_empty_desk_wakes_nobody},
            {"who_waits_behind_a_run_wakes_nobody", t_who_waits_behind_a_run_wakes_nobody},
            {"every_project_starts_again_at_a_tick", t_four_starts_at_a_tick})
