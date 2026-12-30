#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/order/tests/order_kit.h"

enum { ONE = 1, OTHER = 2, STRANGE = 3, CHANGE = 7, LATER = 8, URGENT = 9, BUILD_WAIT_S = 600 + ORDER_BUILD_SPARE_S };

static bool opens(void) {
    return order_kit_open() && order_kit_latest(ONE, 4, 1);
}

static const order_try *now_of(uint32_t project) {
    return &order_kit_line(project)->now;
}

static uint32_t asked_change(uint32_t which) {
    landing_asked asked;
    return order_kit_out(ORDER_WORLD_ASKED, which, &asked, sizeof asked) ? asked.change : 0;
}

static void t_a_silent_build_ends_with_its_time(ctest_t *test) {
    landing_told told;
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE) && order_kit_until(ONE, ORDER_BUILDS), true);
    CHECK_EQ_U64(test, now_of(ONE)->wait_s, BUILD_WAIT_S);
    CHECK_EQ_U64(test, order_kit_tick(BUILD_WAIT_S - 1) && order_kit_count(ORDER_WORLD_TOLD) == 0, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_out(ORDER_WORLD_TOLD, 0, &told, sizeof told), true);
    CHECK_EQ_U64(test, told.verdict, LANDING_VERDICT_NO_ANSWER);
    CHECK_EQ_U64(test, now_of(ONE)->out == 0 && now_of(ONE)->wait_s == ORDER_WAIT_LEAST_S, true);
    CHECK_EQ_U64(test, order_kit_tick(ORDER_WAIT_LEAST_S - 1) && order_kit_count(ORDER_WORLD_ASKED) == 0, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_ASKED) == 1, true);
}

static void t_a_hosted_run_has_two_hours(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE) && order_kit_until(ONE, ORDER_HOSTED), true);
    CHECK_EQ_U64(test, now_of(ONE)->wait_s, ORDER_HOSTED_MOST_S + ORDER_BUILD_SPARE_S);
}

static order_act act_of(const order_book *book, uint32_t stage, uint32_t left_s) {
    const order_kit_settings *settings = order_kit_fill();
    static order_line line;
    order_seen seen = {.book = book, .intake = order_kit_intake(), .projects = &settings->projects, .homes = &settings->homes,
                       .time_us = (int64_t)ORDER_KIT_LONG_S * 1000000};
    line = book->lines[0];
    line.now.stage = stage & UINT8_MAX;
    line.now.out = 1;
    line.now.until_s = ORDER_KIT_LONG_S + left_s;
    line.now.wait_s = ORDER_FIT_MOST_S;
    return order_next(&seen, &line);
}

static order_act act_at(uint32_t stage, uint32_t left_s) {
    return act_of(order_kit_book(), stage, left_s);
}

static order_act act_after(const order_change *row) {
    static order_book book;
    book = *order_kit_book();
    for (uint32_t index = 0; index < ORDER_CHANGES; index++) {
        if (book.changes[index].change == row->change) book.changes[index] = *row;
    }
    return act_of(&book, ORDER_BUILDS, 1);
}

static order_act opens_or_not(const intake_book *intake) {
    const order_kit_settings *settings = order_kit_fill();
    order_seen seen = {.book = order_kit_book(), .intake = intake, .projects = &settings->projects, .homes = &settings->homes,
                       .time_us = (int64_t)ORDER_KIT_LONG_S * 1000000};
    static order_line line;
    line = *order_kit_line(ONE);
    line.now = (order_try){.began = line.now.began, .change = CHANGE, .version = 1, .stage = ORDER_MOVES};
    return order_next(&seen, &line);
}

static void t_nothing_opens_without_the_word_of_the_intake(ctest_t *test) {
    static const intake_book nobody;
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE) && order_kit_until(ONE, ORDER_HOSTED), true);
    CHECK_EQ_U64(test, opens_or_not(order_kit_intake()), ORDER_OPENS);
    CHECK_EQ_U64(test, opens_or_not(&nobody), ORDER_DOES_NOTHING);
}

static void t_who_no_longer_stands_first_is_dropped(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE) && order_kit_until(ONE, ORDER_BUILDS), true);
    static order_change row;
    static order_change held;
    static order_change without_seat;
    static order_change newer;
    static order_change sealed;
    row = *order_change_of(order_kit_book(), CHANGE);
    held = without_seat = newer = sealed = row;
    held.held = LANDING_HELD_NO_FIT;
    without_seat.seat = 0;
    newer.version++;
    sealed.guard = LANDING_GUARD_JUDGE;
    CHECK_EQ_U64(test, act_after(&row), ORDER_DOES_NOTHING);
    CHECK_EQ_U64(test, act_after(&held), ORDER_DROPS);
    CHECK_EQ_U64(test, act_after(&without_seat), ORDER_DROPS);
    CHECK_EQ_U64(test, act_after(&newer), ORDER_DROPS);
    CHECK_EQ_U64(test, act_after(&sealed), ORDER_DROPS);
}

static void t_without_a_place_nothing_is_asked(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_offer(CHANGE, 1, ONE) && order_kit_fits(CHANGE, LANDING_GUARD_NOBODY), true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_ASKED) == 0, true);
}

static void t_what_the_end_of_a_wait_does(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE) && order_kit_until(ONE, ORDER_COMMITS), true);
    CHECK_EQ_U64(test, act_at(ORDER_COMMITS, 1), ORDER_DOES_NOTHING);
    CHECK_EQ_U64(test, act_at(ORDER_COMMITS, 0), ORDER_WANTS_COMMIT);
    CHECK_EQ_U64(test, act_at(ORDER_LISTS, 0), ORDER_TELLS_SILENCE);
    CHECK_EQ_U64(test, act_at(ORDER_HOSTED, 0), ORDER_TELLS_SILENCE);
    CHECK_EQ_U64(test, act_at(ORDER_MOVES, 0), ORDER_DOES_NOTHING);
}

static void t_an_unknown_clock_does_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE), true);
    order_kit_clock_known(false);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_ASKED) == 0, true);
    order_kit_clock_known(true);
    CHECK_EQ_U64(test, order_kit_tick(60) && order_kit_count(ORDER_WORLD_ASKED) == 1, true);
}

static void t_lists_start_no_build_in_the_dark(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE) && order_kit_until(ONE, ORDER_LISTS), true);
    order_kit_clock_known(false);
    CHECK_EQ_U64(test, order_kit_lists(ONE) && order_kit_count(ORDER_WORLD_LISTED) == 1 && order_kit_count(ORDER_WORLD_ASKED) == 0, true);
    order_kit_clock_known(true);
    CHECK_EQ_U64(test, order_kit_until(ONE, ORDER_LISTS) && order_kit_wish(LANDING_WISH_STOP, 0), true);
    CHECK_EQ_U64(test, order_kit_lists(ONE) && order_kit_count(ORDER_WORLD_LISTED) == 1 && order_kit_count(ORDER_WORLD_ASKED) == 0, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_ASKED) == 0, true);
    CHECK_EQ_U64(test, order_kit_wish(LANDING_WISH_OPEN, LANDING_REASON_STOPPED) && order_kit_until(ONE, ORDER_BUILDS), true);
}

static void t_lists_of_a_change_that_lost_its_place(ctest_t *test) {
    landing_asked asked;
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE) && order_kit_ready(LATER, ONE) && order_kit_until(ONE, ORDER_LISTS), true);
    CHECK_EQ_U64(test, order_kit_holds(CHANGE, LANDING_HELD_OWNER) && order_kit_lists(ONE), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_ASKED), 0);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_out(ORDER_WORLD_ASKED, 0, &asked, sizeof asked), true);
    CHECK_EQ_U64(test, asked.change == LATER && asked.form == LANDING_FORM_LIST, true);
}

static void t_a_late_yes_is_looked_for(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_open() && order_kit_latest(OTHER, 4, 1) && order_kit_offer(CHANGE, 1, OTHER), true);
    CHECK_EQ_U64(test, order_kit_fits(CHANGE, LANDING_GUARD_NOBODY) && order_kit_joins(CHANGE, 1, 0), true);
    CHECK_EQ_U64(test, order_kit_until(OTHER, ORDER_COMMITS) && order_kit_commits(OTHER, LANDING_FITTED_FITS) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_line(OTHER)->now.stage, ORDER_HOSTED);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_OPENED), 0);
    CHECK_EQ_U64(test, order_kit_book()->wake_s, ORDER_LOOK_S);
    CHECK_EQ_U64(test, order_kit_yes(CHANGE, 1) && order_kit_count(ORDER_WORLD_OPENED) == 0, true);
    CHECK_EQ_U64(test, order_kit_tick(ORDER_LOOK_S) && order_kit_count(ORDER_WORLD_OPENED) == 1, true);
}

static void t_a_strange_answer_is_a_look_too(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_open() && order_kit_latest(OTHER, 4, 1) && order_kit_offer(CHANGE, 1, OTHER), true);
    CHECK_EQ_U64(test, order_kit_fits(CHANGE, LANDING_GUARD_NOBODY) && order_kit_joins(CHANGE, 1, 0), true);
    CHECK_EQ_U64(test, order_kit_until(OTHER, ORDER_COMMITS) && order_kit_commits(OTHER, LANDING_FITTED_FITS) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_yes(CHANGE, 1) && order_kit_book()->wake_s == ORDER_LOOK_S, true);
    landing_answer_came strange = {.build = order_kit_book()->newest_build + 1, .what = LANDING_CAME_NOT_READABLE};
    order_kit_id(strange.key, 1);
    CHECK_EQ_U64(test, order_kit_step(ORDER_WORLD_ANSWER_CAME, &strange, sizeof strange), EVTEST_OK);
    CHECK_EQ_U64(test, order_kit_book()->wake_s, 1);
}

static void t_a_clock_set_back_ends_the_wait(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE) && order_kit_until(ONE, ORDER_BUILDS), true);
    order_kit_clock(-ORDER_KIT_LONG_S);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_TOLD) == 1, true);
}

static void t_a_start_asks_nothing_twice(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE) && order_kit_until(ONE, ORDER_BUILDS), true);
    uint32_t build = now_of(ONE)->build;
    CHECK_EQ_U64(test, order_kit_start(2) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, now_of(ONE)->build == build && now_of(ONE)->out == 1, true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_ASKED), 0);
    CHECK_EQ_U64(test, order_kit_green(ONE) && now_of(ONE)->stage == ORDER_COMMITS, true);
}

static void t_the_first_of_the_line(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_ready(LATER, ONE) && order_kit_ready(CHANGE, ONE), true);
    CHECK_EQ_U64(test, order_front(order_kit_book(), ONE)->change, CHANGE);
    CHECK_EQ_U64(test, order_kit_ready(URGENT, ONE) && order_kit_joins(URGENT, URGENT, 1), true);
    CHECK_EQ_U64(test, order_front(order_kit_book(), ONE)->change, URGENT);
    CHECK_EQ_U64(test, order_kit_holds(URGENT, LANDING_HELD_OWNER), true);
    CHECK_EQ_U64(test, order_front(order_kit_book(), ONE)->change, CHANGE);
    CHECK_EQ_U64(test, order_front(order_kit_book(), OTHER) == NULL, true);
}

static void t_the_front_waits_for_its_trial(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_offer(CHANGE, 1, ONE) && order_kit_yes(CHANGE, 1) && order_kit_joins(CHANGE, CHANGE, 0), true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_ASKED) == 0, true);
    CHECK_EQ_U64(test, order_kit_fits(CHANGE, LANDING_GUARD_NOBODY) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_ASKED), 1);
}

static bool opens_with_another(void) {
    return opens() && order_kit_ready(CHANGE, ONE) && order_kit_latest(OTHER, 9, 2) && order_kit_ready(LATER, OTHER);
}

static void t_projects_do_not_wait_for_each_other(ctest_t *test) {
    CHECK_EQ_U64(test, opens_with_another() && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_ASKED), 2);
    CHECK_EQ_U64(test, asked_change(0) == CHANGE && asked_change(1) == LATER, true);
    CHECK_EQ_U64(test, order_kit_until(OTHER, ORDER_MOVES), true);
    CHECK_EQ_U64(test, now_of(ONE)->stage, ORDER_LISTS);
    CHECK_EQ_U64(test, order_kit_says_moved(OTHER, LANDING_SAID_DONE), true);
    CHECK_EQ_U64(test, order_kit_line(OTHER)->landing == 10 && order_kit_line(ONE)->landing == 4, true);
}

static void t_only_one_project_leaves_the_hosted_run_out(ctest_t *test) {
    CHECK_EQ_U64(test, opens_with_another() && order_kit_until(OTHER, ORDER_COMMITS), true);
    CHECK_EQ_U64(test, order_kit_commits(OTHER, LANDING_FITTED_FITS) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, now_of(OTHER)->stage == ORDER_MOVES && now_of(OTHER)->out == 1, true);
}

static uint8_t wish_answer(uint8_t what, uint8_t reason) {
    landing_answered answer;
    if (!order_kit_wish(what, reason) || !order_kit_out(ORDER_WORLD_ANSWERED, 0, &answer, sizeof answer)) return 0;
    return answer.result;
}

static const int64_t MICROS = 1000000;

typedef enum gap { GAP_NONE, GAP_IMAGE, GAP_PROGRAM, GAP_LOOK, GAP_RULES, GAP_JUDGE, GAP_CHECKS, GAP_LIMIT, GAP_JOBS, GAP_NAME, GAP_LONG_NAME,
                   GAP_HOME, GAP_LONG_HOME, GAP_MEMORY, GAP_NO_ROW, GAP_NO_HOME, GAP_NOT_A_NAME, GAP_MANY_CHECKS, GAPS } gap;

static void leave_out_proof(order_project *row, gap what) {
    if (what == GAP_IMAGE) memset(row->image, 0, sizeof row->image);
    if (what == GAP_PROGRAM) memset(row->program, 0, sizeof row->program);
    if (what == GAP_LOOK) memset(row->look, 0, sizeof row->look);
    if (what == GAP_RULES) memset(row->rules, 0, sizeof row->rules);
    if (what == GAP_JUDGE) memset(row->judge, 0, sizeof row->judge);
    if (what == GAP_NO_ROW) row->project = 0;
}

static void leave_out_number(order_project *row, gap what) {
    if (what == GAP_CHECKS) row->checks = 0;
    if (what == GAP_MANY_CHECKS) row->checks = BUILDASK_CHECKS + 1;
    if (what == GAP_LIMIT) row->limit_ms = 0;
    if (what == GAP_JOBS) row->hosted_checks = 0;
}

static void leave_out_home(hands_project *home, gap what) {
    if (what == GAP_NAME) memset(home->build_name, 0, sizeof home->build_name);
    if (what == GAP_LONG_NAME) memset(home->build_name, 'a', sizeof home->build_name);
    if (what == GAP_HOME) memset(home->repository, 0, sizeof home->repository);
    if (what == GAP_LONG_HOME) memset(home->repository, 'a', sizeof home->repository);
    if (what == GAP_MEMORY) home->memory_limit_bytes = 0;
    if (what == GAP_NO_HOME) home->project = 0;
    if (what == GAP_NOT_A_NAME) home->build_name[1] = '\n';
}

static bool opens_with_gaps(gap first, gap second) {
    static const uint32_t projects[] = {1, 2, 4};
    static const uint32_t changes[] = {CHANGE, LATER, URGENT};
    order_kit_settings *settings = order_kit_fill();
    leave_out_proof(&settings->projects.rows[0], first);
    leave_out_number(&settings->projects.rows[0], first);
    leave_out_home(&settings->homes.rows[0], first);
    leave_out_proof(&settings->projects.rows[1], second);
    leave_out_number(&settings->projects.rows[1], second);
    leave_out_home(&settings->homes.rows[1], second);
    bool fine = order_kit_open_filled();
    for (uint32_t index = 0; index < 3; index++) fine = fine && order_kit_latest(projects[index], 4, 10 * (index + 1));
    for (uint32_t index = 0; index < 3; index++) fine = fine && order_kit_ready(changes[index], projects[index]);
    return fine;
}

static bool says_gap_of(uint32_t which, uint32_t project) {
    landing_door door;
    if (!order_kit_out(ORDER_WORLD_DOOR, which, &door, sizeof door)) return false;
    return door.project == project && door.reason == LANDING_REASON_NO_SETTINGS && door.state == LANDING_DOOR_BEGINS;
}

static void t_a_gap_in_the_settings_is_said_once(ctest_t *test) {
    for (uint32_t what = GAP_IMAGE; what < GAPS; what++) {
        CHECK_EQ_U64(test, opens_with_gaps((gap)what, GAP_JUDGE) && order_kit_tick(1), true);
        CHECK_EQ_U64(test, what * 10 + (says_gap_of(0, 1) && says_gap_of(1, 2)), what * 10 + 1);
        CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_ASKED), 0);
        CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 0, true);
        CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_ASKED) == 1 && asked_change(0) == URGENT, true);
        CHECK_EQ_U64(test, order_kit_until(4, ORDER_MOVES) && order_kit_says_moved(4, LANDING_SAID_DONE), true);
        CHECK_EQ_U64(test, now_of(1)->stage == ORDER_RESTS && now_of(2)->stage == ORDER_RESTS, true);
    }
}

static bool nothing_wakes_after(uint32_t failures) {
    for (uint32_t count = 0; count < failures; count++) {
        if (!order_kit_tried(CHANGE, LANDING_FITTED_NOT_KNOWN)) return false;
    }
    const order_kit_settings *settings = order_kit_set();
    order_seen seen = {.book = order_kit_book(), .intake = order_kit_intake(), .projects = &settings->projects,
                       .homes = &settings->homes, .time_us = INT64_MAX / 2};
    return order_need(&seen).seconds == 0 && order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 0;
}

static void t_a_gap_is_said_for_a_change_without_a_seat(ctest_t *test) {
    static const gap gaps[] = {GAP_IMAGE, GAP_NO_ROW, GAP_HOME, GAP_NO_HOME};
    for (uint32_t index = 0; index < sizeof gaps / sizeof gaps[0]; index++) {
        order_kit_settings *settings = order_kit_fill();
        leave_out_proof(&settings->projects.rows[0], gaps[index]);
        leave_out_number(&settings->projects.rows[0], gaps[index]);
        leave_out_home(&settings->homes.rows[0], gaps[index]);
        CHECK_EQ_U64(test, order_kit_open_filled() && order_kit_latest(ONE, 4, 1) && order_kit_latest(OTHER, 4, 2), true);
        CHECK_EQ_U64(test, order_kit_offer(LATER, 1, OTHER) && order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 0, true);
        CHECK_EQ_U64(test, order_kit_offer(CHANGE, 1, ONE), true);
        CHECK_EQ_U64(test, order_kit_book()->wake_s, 1);
        CHECK_EQ_U64(test, order_kit_tick(1) && says_gap_of(0, ONE) && order_kit_count(ORDER_WORLD_DOOR) == 1, true);
        CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 0, true);
        CHECK_EQ_U64(test, nothing_wakes_after(INTAKE_FAILURES_MOST + 1), true);
    }
}

static order_seen before_the_end_of_the_gap(uint32_t seconds) {
    const order_kit_settings *settings = order_kit_set();
    order_seen seen = {.book = order_kit_book(), .intake = order_kit_intake(), .projects = &settings->projects, .homes = &settings->homes};
    seen.time_us = ((int64_t)order_kit_line(ONE)->gap_s - seconds) * MICROS;
    return seen;
}

static uint32_t need_before(uint32_t seconds) {
    order_seen seen = before_the_end_of_the_gap(seconds);
    return order_need(&seen).seconds;
}

static order_act act_before(uint32_t seconds) {
    order_seen seen = before_the_end_of_the_gap(seconds);
    return order_next(&seen, order_kit_line(ONE));
}

static uint32_t gaps_said(void) {
    return order_kit_count(ORDER_WORLD_DOOR) != 0 && says_gap_of(0, ONE) ? 1 : 0;
}

static void t_an_order_that_cannot_be_written_is_tried_again(ctest_t *test) {
    order_kit_settings *settings = order_kit_fill();
    leave_out_home(&settings->homes.rows[0], GAP_NOT_A_NAME);
    CHECK_EQ_U64(test, order_kit_open_filled() && order_kit_latest(ONE, 4, 1) && order_kit_ready(CHANGE, ONE), true);
    CHECK_EQ_U64(test, order_kit_tick(1) && gaps_said() == 1, true);
    CHECK_EQ_U64(test, need_before(ORDER_WAIT_MOST_S - 1), ORDER_WAIT_MOST_S - 1);
    CHECK_EQ_U64(test, order_kit_tick(ORDER_WAIT_MOST_S - 1) && order_kit_count(ORDER_WORLD_DOOR) == 0, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 1 && order_kit_line(ONE)->doors == 0, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && gaps_said() == 1, true);
    CHECK_EQ_U64(test, wish_answer(LANDING_WISH_OPEN, LANDING_REASON_NO_SETTINGS), LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, act_before(5), ORDER_ASKS_LISTS);
}

static bool starts_with(gap what, uint64_t starts) {
    order_kit_settings *settings = order_kit_fill();
    leave_out_home(&settings->homes.rows[0], what);
    return order_kit_start_filled(starts);
}

static void t_a_build_that_cannot_be_written_shuts_the_door(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, starts_with(GAP_NOT_A_NAME, 2) && now_of(ONE)->stage == ORDER_LISTS, true);
    CHECK_EQ_U64(test, order_kit_lists(ONE) && order_kit_count(ORDER_WORLD_LISTED) == 1 && gaps_said() == 1, true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_ASKED), 0);
    CHECK_EQ_U64(test, order_kit_folds_again() && order_kit_line(ONE)->doors == 1u << LANDING_REASON_NO_SETTINGS, true);
    CHECK_EQ_U64(test, starts_with(GAP_NONE, 3), true);
    CHECK_EQ_U64(test, order_kit_tick(ORDER_WAIT_MOST_S - 1) && order_kit_line(ONE)->doors != 0, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_line(ONE)->doors == 0, true);
    CHECK_EQ_U64(test, order_kit_until(ONE, ORDER_MOVES), true);
}

static void t_a_gap_is_seen_by_the_rule_itself(ctest_t *test) {
    for (uint32_t what = GAP_IMAGE; what < GAP_NOT_A_NAME; what++) {
        const order_kit_settings *settings = order_kit_fill();
        CHECK_EQ_U64(test, opens_with_gaps((gap)what, GAP_NONE), true);
        order_seen seen = {.book = order_kit_book(), .intake = order_kit_intake(), .projects = &settings->projects,
                           .homes = &settings->homes, .time_us = INT64_MAX / 2};
        CHECK_EQ_U64(test, what * 100 + order_next(&seen, order_kit_line(1)), what * 100 + ORDER_TURNS_THE_DOOR);
        CHECK_EQ_U64(test, what * 100 + order_next(&seen, order_kit_line(2)), what * 100 + ORDER_ASKS_LISTS);
    }
}

static void t_without_a_hosted_run_nobody_counts_its_jobs(ctest_t *test) {
    CHECK_EQ_U64(test, opens_with_gaps(GAP_NONE, GAP_JOBS) && order_kit_until(2, ORDER_MOVES), true);
    CHECK_EQ_U64(test, order_kit_line(2)->doors, 0);
}

static void t_a_project_without_settings_never_starts(ctest_t *test) {
    CHECK_EQ_U64(test, opens() && order_kit_latest(STRANGE, 3, 3) && order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 0, true);
    CHECK_EQ_U64(test, order_kit_ready(CHANGE, STRANGE) && order_kit_tick(1) && says_gap_of(0, STRANGE), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_ASKED), 0);
    CHECK_EQ_U64(test, now_of(STRANGE)->stage, ORDER_RESTS);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_DOOR) == 0, true);
    CHECK_EQ_U64(test, wish_answer(LANDING_WISH_OPEN, LANDING_REASON_NO_SETTINGS), LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, order_kit_tick(1) && says_gap_of(0, STRANGE), true);
}

static void t_stop_and_open_go_for_all_projects(ctest_t *test) {
    landing_door door;
    CHECK_EQ_U64(test, opens_with_another() && wish_answer(LANDING_WISH_STOP, 0) == LANDING_RESULT_TAKEN, true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_DOOR), 2);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_DOOR, 1, &door, sizeof door), true);
    CHECK_EQ_U64(test, door.project == OTHER && door.way == LANDING_WAY_SHUT && door.person == 4, true);
    CHECK_EQ_U64(test, wish_answer(LANDING_WISH_STOP, 0), LANDING_RESULT_TAKEN_ALREADY);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_ASKED) == 0, true);
    CHECK_EQ_U64(test, wish_answer(LANDING_WISH_OPEN, LANDING_REASON_STOPPED), LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_DOOR, 0, &door, sizeof door) && door.way == LANDING_WAY_OPEN, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_ASKED) == 2, true);
}

static void t_one_reason_does_not_open_another(ctest_t *test) {
    landing_door door;
    CHECK_EQ_U64(test, opens() && order_kit_ready(CHANGE, ONE) && order_kit_until(ONE, ORDER_MOVES), true);
    CHECK_EQ_U64(test, order_kit_says_moved(ONE, LANDING_SAID_MOVED_BY_OTHER) && order_kit_wish(LANDING_WISH_STOP, 0), true);
    CHECK_EQ_U64(test, wish_answer(LANDING_WISH_OPEN, LANDING_REASON_STOPPED), LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_DOOR, 0, &door, sizeof door) && door.way == LANDING_WAY_SHUT, true);
    CHECK_EQ_U64(test, order_kit_line(ONE)->doors, 1u << LANDING_REASON_OTHER_WRITER);
}

static void t_a_sealed_change_is_never_asked_about(ctest_t *test) {
    landing_left left;
    CHECK_EQ_U64(test, opens() && order_kit_offer(CHANGE, 1, ONE) && order_kit_fits(CHANGE, LANDING_GUARD_TWO_READERS), true);
    CHECK_EQ_U64(test, order_kit_yes(CHANGE, 1) && order_kit_yes(CHANGE, 2), true);
    CHECK_EQ_U64(test, order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_ASKED), 0);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_LEFT, 0, &left, sizeof left), true);
    CHECK_EQ_U64(test, left.why == LANDING_LEFT_PROTECTED && left.costs == 0, true);
    CHECK_EQ_U64(test, order_kit_line(ONE)->lost, 0);
}

CTEST_SUITE("order_clock", {"a_silent_build_ends_with_its_time", t_a_silent_build_ends_with_its_time},
            {"a_hosted_run_has_two_hours", t_a_hosted_run_has_two_hours}, {"what_the_end_of_a_wait_does", t_what_the_end_of_a_wait_does},
            {"nothing_opens_without_the_word_of_the_intake", t_nothing_opens_without_the_word_of_the_intake},
            {"who_no_longer_stands_first_is_dropped", t_who_no_longer_stands_first_is_dropped},
            {"without_a_place_nothing_is_asked", t_without_a_place_nothing_is_asked},
            {"an_unknown_clock_does_nothing", t_an_unknown_clock_does_nothing},
            {"lists_start_no_build_in_the_dark", t_lists_start_no_build_in_the_dark},
            {"lists_of_a_change_that_lost_its_place", t_lists_of_a_change_that_lost_its_place},
            {"a_late_yes_is_looked_for", t_a_late_yes_is_looked_for},
            {"a_strange_answer_is_a_look_too", t_a_strange_answer_is_a_look_too},
            {"a_clock_set_back_ends_the_wait", t_a_clock_set_back_ends_the_wait}, {"a_start_asks_nothing_twice", t_a_start_asks_nothing_twice},
            {"the_first_of_the_line", t_the_first_of_the_line}, {"the_front_waits_for_its_trial", t_the_front_waits_for_its_trial},
            {"projects_do_not_wait_for_each_other", t_projects_do_not_wait_for_each_other},
            {"only_one_project_leaves_the_hosted_run_out", t_only_one_project_leaves_the_hosted_run_out},
            {"a_gap_in_the_settings_is_said_once", t_a_gap_in_the_settings_is_said_once},
            {"a_gap_is_said_for_a_change_without_a_seat", t_a_gap_is_said_for_a_change_without_a_seat},
            {"an_order_that_cannot_be_written_is_tried_again", t_an_order_that_cannot_be_written_is_tried_again},
            {"a_build_that_cannot_be_written_shuts_the_door", t_a_build_that_cannot_be_written_shuts_the_door},
            {"a_gap_is_seen_by_the_rule_itself", t_a_gap_is_seen_by_the_rule_itself},
            {"without_a_hosted_run_nobody_counts_its_jobs", t_without_a_hosted_run_nobody_counts_its_jobs},
            {"a_project_without_settings_never_starts", t_a_project_without_settings_never_starts},
            {"stop_and_open_go_for_all_projects", t_stop_and_open_go_for_all_projects},
            {"one_reason_does_not_open_another", t_one_reason_does_not_open_another},
            {"a_sealed_change_is_never_asked_about", t_a_sealed_change_is_never_asked_about})
