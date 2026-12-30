#include "ctest/ctest.h"
#include "lib/mod/landing/order/tests/order_kit.h"

enum { ONE = 1, OTHER = 2, CHANGE = 7, LATER = 8, THIRD = 9 };

static const order_try *now_of(uint32_t project) {
    return &order_kit_line(project)->now;
}

static uint32_t doors_now(uint8_t reason) {
    landing_door door;
    uint32_t count = 0;
    for (uint32_t which = 0; order_kit_out(ORDER_WORLD_DOOR, which, &door, sizeof door); which++) {
        if (door.reason == reason && door.state == LANDING_DOOR_BEGINS && door.project == ONE) count++;
    }
    return count;
}

static bool three_wait(void) {
    return order_kit_begins(CHANGE) && order_kit_ready(LATER, ONE) && order_kit_ready(THIRD, ONE);
}

static bool fails(uint32_t change, uint32_t times) {
    for (uint32_t count = 0; count < times; count++) {
        if (!order_kit_tried(change, LANDING_FITTED_NOT_KNOWN)) return false;
    }
    return true;
}

static bool steps_back(uint32_t change, uint32_t witness) {
    if (!fails(change, 1) || !order_kit_fits(witness, LANDING_GUARD_NOBODY) || !fails(change, INTAKE_FAILURES_MOST)) return false;
    return order_change_of(order_kit_book(), change)->held == LANDING_HELD_NO_ANSWER;
}

static bool comes_back(uint32_t change) {
    return order_kit_fits(change, LANDING_GUARD_NOBODY) && order_change_of(order_kit_book(), change)->held == LANDING_HELD_NOT;
}

static void t_the_next_one_goes_on(ctest_t *test) {
    landing_asked asked;
    CHECK_EQ_U64(test, three_wait() && order_kit_latest(ONE, 5, 2) && steps_back(CHANGE, LATER) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_ASKED, 0, &asked, sizeof asked) && asked.change == LATER, true);
    CHECK_EQ_U64(test, comes_back(CHANGE) && order_front(order_kit_book(), ONE)->change == LATER, true);
    CHECK_EQ_U64(test, order_kit_line(ONE)->lost == 0 && order_kit_line(ONE)->doors == 0 && order_kit_folds_again(), true);
}

static void t_two_that_are_held_shut_nothing(ctest_t *test) {
    landing_asked asked;
    CHECK_EQ_U64(test, three_wait() && order_kit_latest(ONE, 5, 2) && steps_back(CHANGE, THIRD) && steps_back(LATER, THIRD), true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_out(ORDER_WORLD_ASKED, 0, &asked, sizeof asked) && asked.change == THIRD, true);
    CHECK_EQ_U64(test, order_kit_line(ONE)->lost == 0 && order_kit_line(ONE)->doors == 0, true);
}

static uint8_t way_at_the_end_of(uint8_t reason) {
    landing_door door;
    if (order_kit_count(ORDER_WORLD_DOOR) != 1 || !order_kit_out(ORDER_WORLD_DOOR, 0, &door, sizeof door)) return 0;
    return door.reason == reason && door.state == LANDING_DOOR_ENDS && door.project == ONE && door.person == 0 ? door.way : 0;
}

static bool is_silent_after_a_landing(void) {
    return order_kit_latest(ONE, 5, 3) && fails(CHANGE, INTAKE_FAILURES_MOST) && order_kit_tick(1);
}

static bool three_wait_beside_another(void) {
    return three_wait() && order_kit_latest(OTHER, 4, 2) && order_kit_ready(THIRD + 1, OTHER);
}

static void t_a_silence_shuts_the_door_and_opens_it(ctest_t *test) {
    CHECK_EQ_U64(test, three_wait_beside_another(), true);
    CHECK_EQ_U64(test, is_silent_after_a_landing() && doors_now(LANDING_REASON_TRIALS_SILENT) == 1, true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_DOOR) == 1 && order_kit_line(OTHER)->doors == 0, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 0, true);
    CHECK_EQ_U64(test, now_of(ONE)->stage * 10 + now_of(OTHER)->stage, ORDER_RESTS * 10 + ORDER_LISTS);
    CHECK_EQ_U64(test, order_change_of(order_kit_book(), CHANGE)->seat == CHANGE && order_kit_book()->wake_s <= ORDER_LOOK_S, true);
    CHECK_EQ_U64(test, order_kit_fits(CHANGE, LANDING_GUARD_NOBODY) && order_kit_tick(ORDER_LOOK_S), true);
    CHECK_EQ_U64(test, way_at_the_end_of(LANDING_REASON_TRIALS_SILENT), LANDING_WAY_OPEN);
    CHECK_EQ_U64(test, order_kit_tick(1) && now_of(ONE)->change == CHANGE && order_kit_folds_again(), true);
}

static bool commit_fails(uint8_t result) {
    return order_kit_commits(ONE, result) && order_kit_count(ORDER_WORLD_LEFT) == 0 && order_kit_tick(ORDER_WAIT_MOST_S);
}

static bool witness_again(void) {
    return order_kit_tried(LATER, LANDING_FITTED_FITS);
}

static uint32_t own_need(void) {
    const order_kit_settings *settings = order_kit_set();
    order_seen seen = {.book = order_kit_book(), .intake = order_kit_intake(), .projects = &settings->projects,
                       .homes = &settings->homes, .time_us = INT64_MAX / 2};
    return order_need(&seen).seconds;
}

static void t_a_silence_is_looked_at_each_minute(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_open() && order_kit_latest(ONE, 4, 1) && order_kit_offer(CHANGE, 1, ONE) && own_need() == 0, true);
    CHECK_EQ_U64(test, fails(CHANGE, 1) && own_need() == ORDER_LOOK_S, true);
    CHECK_EQ_U64(test, fails(CHANGE, INTAKE_FAILURES_MOST) && order_kit_tick(1) && doors_now(LANDING_REASON_TRIALS_SILENT) == 1, true);
    CHECK_EQ_U64(test, own_need(), ORDER_LOOK_S);
}

static void t_who_opens_in_a_silence_opens_until_the_next_look(ctest_t *test) {
    CHECK_EQ_U64(test, three_wait() && is_silent_after_a_landing(), true);
    CHECK_EQ_U64(test, order_kit_wish(LANDING_WISH_OPEN, LANDING_REASON_TRIALS_SILENT) && order_kit_line(ONE)->doors == 0, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && doors_now(LANDING_REASON_TRIALS_SILENT) == 1 && now_of(ONE)->stage == ORDER_RESTS, true);
}

static void t_a_witness_is_no_help_for_a_build(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS) && order_kit_ready(LATER, ONE) && fails(LATER, 1), true);
    CHECK_EQ_U64(test, order_kit_tick(now_of(ONE)->wait_s) && now_of(ONE)->failures == 1, true);
    CHECK_EQ_U64(test, order_kit_fits(LATER, LANDING_GUARD_NOBODY), true);
    CHECK_EQ_U64(test, now_of(ONE)->failures * 10 + now_of(ONE)->others_answer, 10);
}

static void t_a_change_taken_back_ends_its_silence(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS) && order_kit_ready(LATER, ONE), true);
    for (uint32_t count = 0; count < ORDER_FAILURES_MOST; count++) CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_KNOWN), true);
    CHECK_EQ_U64(test, order_kit_line(ONE)->doors, 1u << LANDING_REASON_TRIALS_SILENT);
    CHECK_EQ_U64(test, order_kit_commits(ONE, LANDING_FITTED_NOT_KNOWN) && order_kit_leaves(CHANGE) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, way_at_the_end_of(LANDING_REASON_TRIALS_SILENT), LANDING_WAY_OPEN);
    CHECK_EQ_U64(test, order_kit_tick(1) && now_of(ONE)->change == LATER, true);
}

static void t_only_the_first_witness_gives_new_trials(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS) && order_kit_ready(LATER, ONE), true);
    CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_KNOWN) && witness_again() && now_of(ONE)->failures == 0, true);
    CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_KNOWN) && witness_again() && now_of(ONE)->failures == 1, true);
}

static uint32_t commits_wanted(void) {
    landing_fit_wanted event;
    uint32_t count = 0;
    for (uint32_t which = 0; order_kit_out(ORDER_WORLD_FIT_WANTED, which, &event, sizeof event); which++) count += event.what == LANDING_FIT_COMMITS;
    return count;
}

static bool shuts_for_latest(uint32_t change) {
    return order_kit_tried(change, LANDING_FITTED_LATEST_NOT_HERE) && order_kit_tick(1) && doors_now(LANDING_REASON_LATEST_NOT_HERE) == 1;
}

static void t_a_shut_door_stops_a_try_before_its_commit(ctest_t *test) {
    CHECK_EQ_U64(test, three_wait() && order_kit_tick(1) && shuts_for_latest(LATER) && order_kit_lists(ONE), true);
    CHECK_EQ_U64(test, order_kit_line(ONE)->doors * 10 + now_of(ONE)->stage, (1u << LANDING_REASON_LATEST_NOT_HERE) * 10 + ORDER_BUILDS);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_ASKED) == 0 && now_of(ONE)->out == 0, true);
    CHECK_EQ_U64(test, order_kit_fits(LATER, LANDING_GUARD_NOBODY) && order_kit_tick(1) && order_kit_tick(1) && now_of(ONE)->out == 1, true);
}

static void t_a_silence_ends_beside_a_stop(ctest_t *test) {
    CHECK_EQ_U64(test, three_wait() && is_silent_after_a_landing(), true);
    CHECK_EQ_U64(test, order_kit_wish(LANDING_WISH_STOP, 0) && order_kit_fits(CHANGE, LANDING_GUARD_NOBODY) && order_kit_tick(ORDER_LOOK_S), true);
    CHECK_EQ_U64(test, way_at_the_end_of(LANDING_REASON_TRIALS_SILENT), LANDING_WAY_SHUT);
    CHECK_EQ_U64(test, order_kit_line(ONE)->doors, 1u << LANDING_REASON_STOPPED);
}

static void t_trials_that_never_end_are_said(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_open() && order_kit_latest(ONE, 4, 1) && order_kit_offer(CHANGE, 1, ONE), true);
    for (uint32_t count = 0; count < INTAKE_FAILURES_MOST; count++) {
        CHECK_EQ_U64(test, order_kit_line(ONE)->doors, 0);
        CHECK_EQ_U64(test, order_kit_tick(3000), true);
    }
    CHECK_EQ_U64(test, order_kit_book()->wake_s != 0 && order_kit_book()->wake_s <= ORDER_LOOK_S, true);
    CHECK_EQ_U64(test, order_kit_tick(ORDER_LOOK_S) && doors_now(LANDING_REASON_TRIALS_SILENT) == 1, true);
}

static void t_a_missing_latest_shuts_the_door_at_once(ctest_t *test) {
    CHECK_EQ_U64(test, three_wait_beside_another() && shuts_for_latest(LATER), true);
    CHECK_EQ_U64(test, now_of(OTHER)->stage == ORDER_LISTS && now_of(ONE)->stage == ORDER_RESTS && order_kit_line(OTHER)->doors == 0, true);
    CHECK_EQ_U64(test, order_kit_tried(LATER, LANDING_FITTED_LATEST_NOT_HERE) && order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 0, true);
    CHECK_EQ_U64(test, order_kit_tried(LATER, LANDING_FITTED_NOT_KNOWN) && order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 0, true);
    CHECK_EQ_U64(test, order_kit_fits(LATER, LANDING_GUARD_NOBODY) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, way_at_the_end_of(LANDING_REASON_LATEST_NOT_HERE), LANDING_WAY_OPEN);
    CHECK_EQ_U64(test, order_kit_tick(1) && now_of(ONE)->change == CHANGE, true);
}

static void t_who_shut_the_door_may_leave(ctest_t *test) {
    CHECK_EQ_U64(test, three_wait() && shuts_for_latest(LATER) && order_kit_leaves(LATER) && order_kit_tick(INTAKE_WAIT_LEAST_S), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_FIT_WANTED), 1);
    CHECK_EQ_U64(test, order_kit_fits(CHANGE, LANDING_GUARD_NOBODY) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, way_at_the_end_of(LANDING_REASON_LATEST_NOT_HERE), LANDING_WAY_OPEN);
}

static void t_with_nobody_left_the_door_opens(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_begins(CHANGE) && shuts_for_latest(CHANGE) && order_kit_leaves(CHANGE) && order_kit_tick(ORDER_LOOK_S), true);
    CHECK_EQ_U64(test, way_at_the_end_of(LANDING_REASON_LATEST_NOT_HERE), LANDING_WAY_OPEN);
    CHECK_EQ_U64(test, own_need(), 0);
}

static void t_a_new_latest_opens_the_door(ctest_t *test) {
    CHECK_EQ_U64(test, three_wait() && shuts_for_latest(CHANGE) && order_kit_latest(ONE, 5, 2) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, way_at_the_end_of(LANDING_REASON_LATEST_NOT_HERE), LANDING_WAY_OPEN);
}

static void t_one_door_of_its_own_at_a_time(ctest_t *test) {
    CHECK_EQ_U64(test, three_wait() && is_silent_after_a_landing() && doors_now(LANDING_REASON_TRIALS_SILENT) == 1, true);
    CHECK_EQ_U64(test, shuts_for_latest(LATER) && order_kit_count(ORDER_WORLD_DOOR) == 1, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && way_at_the_end_of(LANDING_REASON_TRIALS_SILENT) == LANDING_WAY_SHUT, true);
    CHECK_EQ_U64(test, order_kit_line(ONE)->doors, 1u << LANDING_REASON_LATEST_NOT_HERE);
}

static void t_a_door_turns_beside_an_open_landing(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_MOVES) && order_kit_ready(LATER, ONE), true);
    CHECK_EQ_U64(test, now_of(ONE)->out == 1 && shuts_for_latest(LATER) && now_of(ONE)->out == 1, true);
    CHECK_EQ_U64(test, order_kit_says_moved(ONE, LANDING_SAID_DONE) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, way_at_the_end_of(LANDING_REASON_LATEST_NOT_HERE), LANDING_WAY_OPEN);
}

static void t_a_stop_holds_up_a_commit(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS) && order_kit_commits(ONE, LANDING_FITTED_NOT_KNOWN), true);
    CHECK_EQ_U64(test, order_kit_wish(LANDING_WISH_STOP, 0) && order_kit_tick(ORDER_WAIT_MOST_S) && commits_wanted() == 0, true);
    CHECK_EQ_U64(test, order_kit_wish(LANDING_WISH_OPEN, LANDING_REASON_STOPPED) && order_kit_tick(1) && commits_wanted() == 1, true);
}

static void t_a_witness_does_not_end_a_running_commit(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS) && order_kit_ready(LATER, ONE), true);
    CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_KNOWN) && now_of(ONE)->out == 1 && witness_again(), true);
    CHECK_EQ_U64(test, now_of(ONE)->others_answer == 1 && order_kit_tick(1) && commits_wanted() == 0, true);
}

static void t_a_door_turns_beside_a_running_build(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS) && order_kit_ready(LATER, ONE) && shuts_for_latest(LATER), true);
    CHECK_EQ_U64(test, now_of(ONE)->out == 1 && order_kit_fits(LATER, LANDING_GUARD_NOBODY) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, way_at_the_end_of(LANDING_REASON_LATEST_NOT_HERE), LANDING_WAY_OPEN);
    CHECK_EQ_U64(test, now_of(ONE)->out == 1 && order_kit_green(ONE) && now_of(ONE)->stage == ORDER_COMMITS, true);
}

static void t_a_hold_and_a_door_that_end_together_wake_the_line(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_open() && order_kit_latest(ONE, 4, 1) && order_kit_offer(CHANGE, 1, ONE), true);
    CHECK_EQ_U64(test, order_kit_fits(CHANGE, LANDING_GUARD_NOBODY) && order_kit_yes(CHANGE, 1), true);
    CHECK_EQ_U64(test, order_kit_fits(CHANGE, LANDING_GUARD_TWO_READERS), true);
    CHECK_EQ_U64(test, order_change_of(order_kit_book(), CHANGE)->held, LANDING_HELD_TWO_READERS);
    CHECK_EQ_U64(test, shuts_for_latest(CHANGE) && order_kit_fits(CHANGE, LANDING_GUARD_NOBODY), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_HELD) == 1 && order_kit_book()->wake_s == 1, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && way_at_the_end_of(LANDING_REASON_LATEST_NOT_HERE) == LANDING_WAY_OPEN, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && now_of(ONE)->change == CHANGE && now_of(ONE)->stage == ORDER_LISTS, true);
}

static void t_a_commit_without_latest_is_not_its_fault(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS), true);
    for (uint32_t count = 0; count <= ORDER_FAILURES_MOST; count++) {
        CHECK_EQ_U64(test, order_kit_commits(ONE, LANDING_FITTED_LATEST_NOT_HERE) && order_kit_tick(1), true);
        CHECK_EQ_U64(test, count * 10 + doors_now(LANDING_REASON_LATEST_NOT_HERE), count * 10 + (count == 0));
        CHECK_EQ_U64(test, order_kit_tick(ORDER_WAIT_MOST_S) && commits_wanted() == 1, true);
    }
    CHECK_EQ_U64(test, order_kit_commits(ONE, LANDING_FITTED_FITS) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, way_at_the_end_of(LANDING_REASON_LATEST_NOT_HERE), LANDING_WAY_OPEN);
    CHECK_EQ_U64(test, now_of(ONE)->stage == ORDER_HOSTED && order_kit_line(ONE)->lost == 0, true);
}

static void t_a_commit_that_alone_misses_latest_goes_elsewhere(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS) && order_kit_ready(LATER, ONE), true);
    CHECK_EQ_U64(test, order_kit_commits(ONE, LANDING_FITTED_LATEST_NOT_HERE) && order_kit_fits(LATER, LANDING_GUARD_NOBODY), true);
    CHECK_EQ_U64(test, now_of(ONE)->others_answer * 10 + now_of(ONE)->failures, 10);
    for (uint32_t count = 0; count < ORDER_FAILURES_MOST; count++) {
        CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_tick(ORDER_WAIT_MOST_S) && order_kit_count(ORDER_WORLD_LEFT) == 0, true);
        CHECK_EQ_U64(test, order_kit_commits(ONE, LANDING_FITTED_LATEST_NOT_HERE) && order_kit_fits(LATER, LANDING_GUARD_NOBODY), true);
    }
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_LEFT) == 1, true);
    CHECK_EQ_U64(test, order_kit_last_left()->why, LANDING_LEFT_NO_ANSWER);
}

static void t_a_witness_ends_the_pause_of_a_commit(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS) && order_kit_ready(LATER, ONE), true);
    CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_KNOWN) && order_kit_commits(ONE, LANDING_FITTED_NOT_KNOWN) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, now_of(ONE)->wait_s != 0 && commits_wanted() == 0 && witness_again() && now_of(ONE)->wait_s == 0, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && commits_wanted() == 1, true);
}

static void t_a_commit_waits_for_a_witness(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS) && order_kit_ready(LATER, ONE), true);
    for (uint32_t count = 1; count < ORDER_FAILURES_MOST; count++) CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_KNOWN), true);
    CHECK_EQ_U64(test, order_kit_line(ONE)->doors, 0);
    CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_KNOWN) && doors_now(LANDING_REASON_TRIALS_SILENT) == 1, true);
    CHECK_EQ_U64(test, order_kit_tick(1), true);
    CHECK_EQ_U64(test, commits_wanted() * 10 + order_kit_count(ORDER_WORLD_FIT_WANTED), 12);
    CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_KNOWN) && order_kit_count(ORDER_WORLD_DOOR) == 0, true);
    CHECK_EQ_U64(test, now_of(ONE)->out == 1 && order_kit_fits(LATER, LANDING_GUARD_NOBODY), true);
    for (uint32_t count = 1; count < ORDER_FAILURES_MOST; count++) CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_KNOWN) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_line(ONE)->doors, 0);
    CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_KNOWN) && order_kit_count(ORDER_WORLD_LEFT) == 1, true);
    CHECK_EQ_U64(test, order_kit_last_left()->why, LANDING_LEFT_NO_ANSWER);
}

static void t_a_commit_that_answers_ends_the_silence(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS), true);
    for (uint32_t count = 0; count < ORDER_FAILURES_MOST; count++) CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_KNOWN), true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_commits(ONE, LANDING_FITTED_FITS) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, way_at_the_end_of(LANDING_REASON_TRIALS_SILENT), LANDING_WAY_OPEN);
    CHECK_EQ_U64(test, now_of(ONE)->stage == ORDER_HOSTED && order_kit_folds_again(), true);
}

static void t_a_commit_that_does_not_fit_needs_no_witness(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS), true);
    for (uint32_t count = 0; count < ORDER_FAILURES_MOST; count++) CHECK_EQ_U64(test, commit_fails(LANDING_FITTED_NOT_LATEST), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_LEFT) == 1 && order_kit_line(ONE)->doors == 0, true);
}

static void t_a_stop_ends_the_asking_for_latest(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS) && order_kit_commits(ONE, LANDING_FITTED_LATEST_NOT_HERE), true);
    CHECK_EQ_U64(test, order_kit_wish(LANDING_WISH_STOP, 0) && order_kit_tick(ORDER_WAIT_MOST_S), true);
    CHECK_EQ_U64(test, commits_wanted(), 0);
}

static void t_an_old_trial_turns_no_door(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS), true);
    uint64_t wanted = now_of(ONE)->wanted;
    CHECK_EQ_U64(test, order_kit_latest(ONE, 5, 2), true);
    landing_fitted old = {.wanted = wanted, .change = CHANGE, .version = 1, .on_landing = 4, .step = 1, .steps = 1,
                          .result = LANDING_FITTED_LATEST_NOT_HERE, .id_bytes = ORDER_KIT_ID_BYTES, .tree_kind = LANDING_TREE_GIT};
    CHECK_EQ_U64(test, order_kit_step(ORDER_WORLD_FITTED, &old, sizeof old), EVTEST_OK);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 0 && order_kit_line(ONE)->doors == 0, true);
    CHECK_EQ_U64(test, shuts_for_latest(CHANGE), true);
    old.result = LANDING_FITTED_NOT_HERE;
    CHECK_EQ_U64(test, order_kit_step(ORDER_WORLD_FITTED, &old, sizeof old), EVTEST_OK);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 0 && order_kit_line(ONE)->doors != 0, true);
}

CTEST_SUITE("order_lost", {"the_next_one_goes_on", t_the_next_one_goes_on},
            {"two_that_are_held_shut_nothing", t_two_that_are_held_shut_nothing},
            {"a_silence_shuts_the_door_and_opens_it", t_a_silence_shuts_the_door_and_opens_it},
            {"a_silence_is_looked_at_each_minute", t_a_silence_is_looked_at_each_minute},
            {"who_opens_in_a_silence_opens_until_the_next_look", t_who_opens_in_a_silence_opens_until_the_next_look},
            {"a_witness_is_no_help_for_a_build", t_a_witness_is_no_help_for_a_build},
            {"a_change_taken_back_ends_its_silence", t_a_change_taken_back_ends_its_silence},
            {"only_the_first_witness_gives_new_trials", t_only_the_first_witness_gives_new_trials},
            {"a_shut_door_stops_a_try_before_its_commit", t_a_shut_door_stops_a_try_before_its_commit},
            {"a_silence_ends_beside_a_stop", t_a_silence_ends_beside_a_stop},
            {"trials_that_never_end_are_said", t_trials_that_never_end_are_said},
            {"a_missing_latest_shuts_the_door_at_once", t_a_missing_latest_shuts_the_door_at_once},
            {"who_shut_the_door_may_leave", t_who_shut_the_door_may_leave},
            {"with_nobody_left_the_door_opens", t_with_nobody_left_the_door_opens},
            {"a_new_latest_opens_the_door", t_a_new_latest_opens_the_door},
            {"one_door_of_its_own_at_a_time", t_one_door_of_its_own_at_a_time},
            {"a_door_turns_beside_an_open_landing", t_a_door_turns_beside_an_open_landing},
            {"a_stop_holds_up_a_commit", t_a_stop_holds_up_a_commit},
            {"a_witness_does_not_end_a_running_commit", t_a_witness_does_not_end_a_running_commit},
            {"a_door_turns_beside_a_running_build", t_a_door_turns_beside_a_running_build},
            {"a_hold_and_a_door_that_end_together_wake_the_line", t_a_hold_and_a_door_that_end_together_wake_the_line},
            {"a_commit_without_latest_is_not_its_fault", t_a_commit_without_latest_is_not_its_fault},
            {"a_commit_that_alone_misses_latest_goes_elsewhere", t_a_commit_that_alone_misses_latest_goes_elsewhere},
            {"a_witness_ends_the_pause_of_a_commit", t_a_witness_ends_the_pause_of_a_commit},
            {"a_commit_waits_for_a_witness", t_a_commit_waits_for_a_witness},
            {"a_commit_that_answers_ends_the_silence", t_a_commit_that_answers_ends_the_silence},
            {"a_commit_that_does_not_fit_needs_no_witness", t_a_commit_that_does_not_fit_needs_no_witness},
            {"a_stop_ends_the_asking_for_latest", t_a_stop_ends_the_asking_for_latest},
            {"an_old_trial_turns_no_door", t_an_old_trial_turns_no_door})
