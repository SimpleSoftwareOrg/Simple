#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/appjudge/src/appjudge_internal.h"
#include "lib/sim/appjudge/tests/appjudge_toy.h"

enum { WAKE_S = 50, BEFORE_MS = 700, PAST_MS = 1500, OFTEN_MS = 25000, OFTEN_S = 10, GUESTS = 2, SECOND_MS = 1000, SECOND_US = 1000000 };

typedef core_str_t (*visit_fn)(void);

static const visit_fn ways[] = {judgetoy_visit, judgetoy_ask};

enum { WAYS = sizeof ways / sizeof ways[0] };

static const appjudge_row *restarts(void) {
    return judgetoy_row(APPJUDGE_OTHER_AFTER_RESTART);
}

static bool opened(const judgetoy_plan *plan) {
    return judgetoy_open(plan, NULL, 0) && judgetoy_step("add\n") == HOSTSIM_RUNNING;
}

static bool visited(void) {
    return appjudge_visit(&judgetoy_judge, &judgetoy_sim);
}

static bool noted(core_str_t screen) {
    return appjudge_screen(&judgetoy_judge, &judgetoy_sim, screen);
}

static bool again(visit_fn way) {
    return judgetoy_crash() && judgetoy_start() && judgetoy_back(way);
}

static bool compared(const judgetoy_plan *plan, visit_fn way) {
    return opened(plan) && visited() && noted(way()) && again(way);
}

static void holds(ctest_t *test) {
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_HOLDS);
    CHECK_EQ_U64(test, restarts()->looked, 1);
    CHECK_EQ_U64(test, restarts()->passed_over, 0);
}

static void broken(ctest_t *test) {
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_BROKEN);
    CHECK_EQ_U64(test, restarts()->passed_over, 0);
}

static void passed_over(ctest_t *test, const char *why) {
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_NEVER_LOOKED);
    CHECK_EQ_U64(test, restarts()->passed_over, 1);
    CHECK_EQ_STR(test, restarts()->why, why);
}

static void t_the_same_screen_over_http_holds(ctest_t *test) {
    CHECK(test, compared(&(judgetoy_plan){.hides_nothing = true}, judgetoy_ask));
    CHECK(test, core_str_find(judgetoy_ask(), core_str_from_cstr("\"count\":1")) != CORE_NPOS);
    holds(test);
}

static void t_another_screen_is_passed_over_when_the_request_changed_the_state(ctest_t *test) {
    CHECK(test, !compared(&(judgetoy_plan){.hides_nothing = true, .odd_screen = true}, judgetoy_ask));
    passed_over(test, "toy.served");
}

static void t_a_part_that_nobody_sees_excuses_nothing(ctest_t *test) {
    for (uint32_t way = 0; way < WAYS; way++) {
        CHECK(test, compared(&(judgetoy_plan){.odd_screen = true}, ways[way]));
        broken(test);
        CHECK(test, compared(&(judgetoy_plan){.forgets = true}, ways[way]));
        broken(test);
    }
}

static void t_an_app_that_counts_its_readers_is_passed_over(ctest_t *test) {
    CHECK(test, !compared(&(judgetoy_plan){.counts_visits = true}, judgetoy_visit));
    passed_over(test, "toy.guests");
    CHECK(test, !compared(&(judgetoy_plan){.counts_visits = true}, judgetoy_ask));
    passed_over(test, "toy.served");
}

static bool with_guests(const judgetoy_plan *plan, visit_fn way) {
    uint32_t guests[GUESTS];
    core_str_t screen;
    if (!opened(plan) || !visited()) return false;
    for (uint32_t index = 0; index < GUESTS; index++) guests[index] = judgetoy_guest_comes();
    screen = way();
    for (uint32_t index = 0; index < GUESTS; index++) judgetoy_guest_leaves(guests[index]);
    return noted(screen);
}

static void t_another_visitor_at_the_same_time_may_change_the_screen(ctest_t *test) {
    for (uint32_t way = 0; way < WAYS; way++) {
        CHECK(test, with_guests(&(judgetoy_plan){.shows_guests = true}, ways[way]));
        CHECK(test, !again(ways[way]));
        passed_over(test, way == 0 ? "toy.guests" : "toy.view");
    }
}

static void t_another_visitor_that_nobody_sees_excuses_nothing(ctest_t *test) {
    CHECK(test, with_guests(&(judgetoy_plan){.odd_screen = true}, judgetoy_visit));
    CHECK(test, again(judgetoy_visit));
    broken(test);
}

static bool alone_again(const judgetoy_plan *plan, const appjudge_unseen *unseen, uint32_t rows) {
    const appjudge_config config = {.application = judgetoy_application(), .unseen = unseen, .unseen_count = rows};
    if (!opened(plan) || !appjudge_init(&judgetoy_judge, &config)) return false;
    (void)judgetoy_guest_comes();
    if (!visited() || !noted(judgetoy_ask()) || !judgetoy_crash()) return false;
    judgetoy_process_began();
    if (hostsim_start(&judgetoy_sim) != HOSTSIM_RUNNING) return false;
    return hostsim_settle_calm(&judgetoy_sim) == HOSTSIM_RUNNING && judgetoy_back(judgetoy_ask);
}

static const appjudge_unseen rows[] = {{"toy.served", "nobody is shown how many asked"},
                                       {"toy.guests", "a false row, the screen shows it"}};

static void t_what_an_app_resets_at_the_start_is_no_loss(ctest_t *test) {
    CHECK(test, !alone_again(&(judgetoy_plan){.shows_guests = true}, rows, 1));
    passed_over(test, "toy.guests");
}

static void t_a_reset_at_the_start_does_not_hide_a_loss(ctest_t *test) {
    CHECK(test, alone_again(&(judgetoy_plan){.shows_guests = true, .forgets = true}, rows, 1));
    broken(test);
    CHECK_EQ_STR(test, restarts()->first.what, "toy.view");
}

static void t_a_row_for_a_part_that_is_shown_makes_a_wrong_verdict(ctest_t *test) {
    CHECK(test, alone_again(&(judgetoy_plan){.shows_guests = true}, rows, 2));
    broken(test);
    CHECK(test, restarts()->first.what == NULL);
}

static void t_every_reason_is_counted(ctest_t *test) {
    CHECK(test, opened(&(judgetoy_plan){.shows_guests = true}));
    CHECK(test, appjudge_reason_at(&judgetoy_judge, 0) == NULL);
    for (uint32_t turn = 0; turn < 3; turn++) {
        CHECK(test, visited() && noted(ways[turn % WAYS]()));
        CHECK(test, judgetoy_crash() && judgetoy_start());
        CHECK(test, !appjudge_back(&judgetoy_judge, &judgetoy_sim, core_str_from_cstr("other")));
    }
    CHECK_EQ_U64(test, restarts()->passed_over, 3);
    CHECK_EQ_STR(test, appjudge_reason_at(&judgetoy_judge, 0)->why, "toy.guests");
    CHECK_EQ_U64(test, appjudge_reason_at(&judgetoy_judge, 0)->count, 2);
    CHECK_EQ_STR(test, appjudge_reason_at(&judgetoy_judge, 1)->why, "toy.served");
    CHECK_EQ_U64(test, appjudge_reason_at(&judgetoy_judge, 1)->count, 1);
}

static uint32_t visitors(void) {
    return appjudge_read(&judgetoy_judge, &judgetoy_sim) ? judgetoy_judge.visitors : 0;
}

static void t_a_visitor_who_comes_and_leaves_is_one_visitor(ctest_t *test) {
    for (uint32_t way = 0; way < WAYS; way++) {
        CHECK(test, opened(&(judgetoy_plan){0}) && visited());
        CHECK_EQ_U64(test, visitors(), 0);
        (void)ways[way]();
        CHECK_EQ_U64(test, visitors(), 1);
        (void)ways[way]();
        CHECK_EQ_U64(test, visitors(), 2);
    }
}

static void t_a_named_visitor_who_stays_is_a_visitor(ctest_t *test) {
    CHECK(test, opened(&(judgetoy_plan){.names_person = true}) && visited());
    (void)judgetoy_guest_comes();
    CHECK_EQ_U64(test, visitors(), 1);
}

static void t_a_named_visitor_is_one_visitor_too(ctest_t *test) {
    CHECK(test, opened(&(judgetoy_plan){.names_person = true}) && visited());
    (void)judgetoy_visit();
    CHECK_EQ_U64(test, visitors(), 1);
    CHECK(test, compared(&(judgetoy_plan){.names_person = true}, judgetoy_visit));
    holds(test);
}

static void somebody_else_leaves(ctest_t *test, bool named) {
    uint32_t guest;
    uint64_t conn;
    CHECK(test, opened(&(judgetoy_plan){.names_person = named}) && visited());
    guest = judgetoy_guest_comes();
    CHECK_EQ_U64(test, visitors(), 1);
    conn = judgetoy_judge.visitor;
    CHECK(test, visited());
    (void)judgetoy_visit();
    CHECK_EQ_U64(test, visitors(), 1);
    judgetoy_guest_leaves(guest);
    CHECK_EQ_U64(test, visitors(), 2);
    guest = judgetoy_guest_comes();
    CHECK(test, visitors() == 3 && judgetoy_judge.visitor > conn);
    conn = judgetoy_judge.visitor;
    CHECK(test, visited());
    (void)judgetoy_ask();
    CHECK_EQ_U64(test, visitors(), 1);
    judgetoy_judge.visitor = conn;
    judgetoy_guest_leaves(guest);
    CHECK_EQ_U64(test, visitors(), 2);
}

static void t_somebody_else_who_leaves_is_another_visitor(ctest_t *test) {
    somebody_else_leaves(test, false);
}

static void t_somebody_named_who_leaves_is_another_visitor(ctest_t *test) {
    somebody_else_leaves(test, true);
}

static void t_a_refused_request_is_a_visit(ctest_t *test) {
    const hostsim_request request = {.path = core_str_from_cstr("/nowhere"), .body = core_str_from_cstr("{}")};
    uint32_t marks = 0;
    CHECK(test, opened(&(judgetoy_plan){0}) && visited());
    CHECK(test, hostsim_post(&judgetoy_sim, hostsim_now(&judgetoy_sim), &request) != 0);
    CHECK_EQ_I64(test, hostsim_run_for(&judgetoy_sim, BEFORE_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, visitors(), 1);
    for (uint32_t index = 0; index < APPJUDGE_SELECTORS; index++) marks |= judgetoy_judge.marks[index];
    CHECK_EQ_U64(test, marks, APPJUDGE_BY_VISITOR);
}

static void t_a_visit_that_writes_to_the_screen_needs_to_be_alone(ctest_t *test) {
    CHECK(test, with_guests(&(judgetoy_plan){.odd_screen = true}, judgetoy_ask));
    CHECK(test, !again(judgetoy_ask));
    passed_over(test, "toy.view");
}

static void t_a_loss_is_told_from_a_visit_only_when_the_visit_is_marked(ctest_t *test) {
    const judgetoy_plan plan = {.forgets = true};
    CHECK(test, opened(&plan) && visited() && noted(judgetoy_ask()));
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK(test, !appjudge_back(&judgetoy_judge, &judgetoy_sim, judgetoy_ask()));
    passed_over(test, "toy.view");
    CHECK(test, compared(&plan, judgetoy_ask));
    broken(test);
}

static void t_a_change_before_the_second_visit_is_not_forgotten(ctest_t *test) {
    CHECK(test, opened(&(judgetoy_plan){0}) && visited() && noted(judgetoy_ask()));
    CHECK(test, judgetoy_crash() && judgetoy_start());
    (void)judgetoy_press("add\n");
    CHECK(test, visited() && visited());
    CHECK(test, !judgetoy_back(judgetoy_ask));
    passed_over(test, "toy.view");
}

static int64_t wake_us(void) {
    return ((int64_t)HOSTSIM_WALL_START + WAKE_S) * SECOND_US;
}

static bool shortly_before_the_tick(const judgetoy_plan *plan) {
    int64_t left_ms;
    if (!opened(plan)) return false;
    left_ms = wake_us() / SECOND_MS - BEFORE_MS - hostsim_wall_ms(&judgetoy_sim);
    return left_ms > 0 && hostsim_run_for(&judgetoy_sim, left_ms & INT64_MAX) == HOSTSIM_RUNNING;
}

static bool ticks_in_the_visit(visit_fn way, uint64_t lasts_ms) {
    core_str_t screen;
    if (!visited()) return false;
    screen = way();
    return hostsim_run_for(&judgetoy_sim, lasts_ms) == HOSTSIM_RUNNING && noted(screen);
}

static void t_what_falls_due_during_the_visit_may_change_the_screen(ctest_t *test) {
    const judgetoy_plan plan = {.wake_s = WAKE_S, .due_us = wake_us()};
    CHECK(test, shortly_before_the_tick(&plan));
    CHECK_EQ_U64(test, judgetoy_view_of()->due, 0);
    CHECK(test, ticks_in_the_visit(judgetoy_ask, PAST_MS));
    CHECK_EQ_U64(test, judgetoy_view_of()->due, 1);
    CHECK(test, !again(judgetoy_ask));
    passed_over(test, "toy.view");
}

static void t_a_tick_that_changes_nothing_excuses_nothing(ctest_t *test) {
    const judgetoy_plan plan = {.wake_s = WAKE_S, .odd_screen = true};
    for (uint32_t way = 0; way < WAYS; way++) {
        CHECK(test, shortly_before_the_tick(&plan));
        CHECK(test, ticks_in_the_visit(ways[way], PAST_MS));
        CHECK(test, again(ways[way]));
        broken(test);
    }
}

static void t_two_ticks_may_change_the_state_and_change_it_back(ctest_t *test) {
    CHECK(test, opened(&(judgetoy_plan){.wake_s = OFTEN_S, .odd_screen = true}));
    CHECK(test, ticks_in_the_visit(judgetoy_ask, OFTEN_MS));
    CHECK(test, !again(judgetoy_ask));
    passed_over(test, "toy.owed");
}

static void t_ticks_do_not_hide_the_same_screen(ctest_t *test) {
    CHECK(test, opened(&(judgetoy_plan){.wake_s = OFTEN_S}));
    CHECK(test, ticks_in_the_visit(judgetoy_ask, OFTEN_MS));
    CHECK(test, again(judgetoy_ask));
    holds(test);
}

static void t_a_press_before_the_crash_may_change_the_screen(ctest_t *test) {
    CHECK(test, opened(&(judgetoy_plan){0}) && visited() && noted(judgetoy_ask()));
    (void)judgetoy_press("add\n");
    CHECK(test, !again(judgetoy_ask));
    passed_over(test, "toy.view");
}

static void t_a_start_during_the_visit_ends_the_visit(ctest_t *test) {
    CHECK(test, opened(&(judgetoy_plan){.forgets = true}) && visited());
    (void)judgetoy_ask();
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK(test, !noted(judgetoy_ask()));
    CHECK(test, !again(judgetoy_ask));
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_NEVER_LOOKED);
}

static void t_a_visitor_who_got_nothing_leaves_no_note(ctest_t *test) {
    CHECK(test, opened(&(judgetoy_plan){0}) && visited());
    CHECK(test, !noted((core_str_t){NULL, 0}));
    CHECK(test, !again(judgetoy_ask));
    CHECK_EQ_I64(test, restarts()->state, APPJUDGE_NEVER_LOOKED);
}

static void t_a_visitor_who_gets_nothing_after_the_start_is_found(ctest_t *test) {
    CHECK(test, opened(&(judgetoy_plan){0}) && visited() && noted(judgetoy_ask()));
    CHECK(test, judgetoy_crash() && judgetoy_start());
    CHECK(test, appjudge_back(&judgetoy_judge, &judgetoy_sim, (core_str_t){NULL, 0}));
    broken(test);
}

static void t_a_new_visit_without_a_restart_forgets_the_note(ctest_t *test) {
    CHECK(test, opened(&(judgetoy_plan){0}) && visited() && noted(judgetoy_ask()));
    CHECK(test, visited());
    CHECK(test, !again(judgetoy_ask));
    CHECK_EQ_U64(test, restarts()->passed_over, 0);
}

static void t_a_part_is_hidden_only_by_its_name_and_with_a_reason(ctest_t *test) {
    static appjudge judge;
    const appjudge_unseen tried[] = {{"toy.view", "a reason"}, {"toy.view", "  "}, {"toy.nothing", "a reason"},
                                    {NULL, "a reason"}, {"toy.view", NULL}};
    appjudge_config config = {.application = judgetoy_application(), .unseen_count = 1};
    CHECK(test, !appjudge_init(&judge, &config));
    for (uint32_t index = 0; index < sizeof tried / sizeof tried[0]; index++) {
        config.unseen = &tried[index];
        CHECK_EQ_I64(test, appjudge_init(&judge, &config), index == 0);
        CHECK_EQ_I64(test, appjudge_row_of(&judge, APPJUDGE_GROWS) != NULL, index == 0);
    }
}

CTEST_SUITE("appjudge_visit",
            {"the_same_screen_over_http_holds", t_the_same_screen_over_http_holds},
            {"another_screen_is_passed_over_when_the_request_changed_the_state",
             t_another_screen_is_passed_over_when_the_request_changed_the_state},
            {"a_part_that_nobody_sees_excuses_nothing", t_a_part_that_nobody_sees_excuses_nothing},
            {"an_app_that_counts_its_readers_is_passed_over", t_an_app_that_counts_its_readers_is_passed_over},
            {"another_visitor_at_the_same_time_may_change_the_screen",
             t_another_visitor_at_the_same_time_may_change_the_screen},
            {"another_visitor_that_nobody_sees_excuses_nothing",
             t_another_visitor_that_nobody_sees_excuses_nothing},
            {"what_an_app_resets_at_the_start_is_no_loss", t_what_an_app_resets_at_the_start_is_no_loss},
            {"a_reset_at_the_start_does_not_hide_a_loss", t_a_reset_at_the_start_does_not_hide_a_loss},
            {"a_row_for_a_part_that_is_shown_makes_a_wrong_verdict",
             t_a_row_for_a_part_that_is_shown_makes_a_wrong_verdict},
            {"every_reason_is_counted", t_every_reason_is_counted},
            {"a_named_visitor_who_stays_is_a_visitor", t_a_named_visitor_who_stays_is_a_visitor},
            {"a_named_visitor_is_one_visitor_too", t_a_named_visitor_is_one_visitor_too},
            {"a_visitor_who_comes_and_leaves_is_one_visitor", t_a_visitor_who_comes_and_leaves_is_one_visitor},
            {"somebody_else_who_leaves_is_another_visitor", t_somebody_else_who_leaves_is_another_visitor},
            {"somebody_named_who_leaves_is_another_visitor", t_somebody_named_who_leaves_is_another_visitor},
            {"a_refused_request_is_a_visit", t_a_refused_request_is_a_visit},
            {"a_visit_that_writes_to_the_screen_needs_to_be_alone",
             t_a_visit_that_writes_to_the_screen_needs_to_be_alone},
            {"a_loss_is_told_from_a_visit_only_when_the_visit_is_marked",
             t_a_loss_is_told_from_a_visit_only_when_the_visit_is_marked},
            {"a_change_before_the_second_visit_is_not_forgotten",
             t_a_change_before_the_second_visit_is_not_forgotten},
            {"what_falls_due_during_the_visit_may_change_the_screen",
             t_what_falls_due_during_the_visit_may_change_the_screen},
            {"a_tick_that_changes_nothing_excuses_nothing", t_a_tick_that_changes_nothing_excuses_nothing},
            {"two_ticks_may_change_the_state_and_change_it_back",
             t_two_ticks_may_change_the_state_and_change_it_back},
            {"ticks_do_not_hide_the_same_screen", t_ticks_do_not_hide_the_same_screen},
            {"a_press_before_the_crash_may_change_the_screen", t_a_press_before_the_crash_may_change_the_screen},
            {"a_start_during_the_visit_ends_the_visit", t_a_start_during_the_visit_ends_the_visit},
            {"a_visitor_who_got_nothing_leaves_no_note", t_a_visitor_who_got_nothing_leaves_no_note},
            {"a_visitor_who_gets_nothing_after_the_start_is_found",
             t_a_visitor_who_gets_nothing_after_the_start_is_found},
            {"a_new_visit_without_a_restart_forgets_the_note", t_a_new_visit_without_a_restart_forgets_the_note},
            {"a_part_is_hidden_only_by_its_name_and_with_a_reason",
             t_a_part_is_hidden_only_by_its_name_and_with_a_reason})
