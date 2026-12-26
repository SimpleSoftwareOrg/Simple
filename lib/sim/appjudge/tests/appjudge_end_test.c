#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/appjudge/tests/appjudge_toy.h"

enum { MS_US = 1000, GRACE_MS = 120000, DEADLINE_S = 100, LONG_STEP_MS = 25000, MANY = 130 };

static const core_str_t nothing = {NULL, 0};

static bool open_deaf(uint32_t wake_s) {
    return judgetoy_open(&(judgetoy_plan){.deaf = true, .wake_s = wake_s}, NULL, 0);
}

static void t_a_tick_of_the_clock_is_no_answer(ctest_t *test) {
    CHECK(test, open_deaf(10));
    CHECK(test, appjudge_begin(&judgetoy_judge, &judgetoy_sim));
    CHECK_EQ_U64(test, judgetoy_press("other\n").len, 0);
    CHECK_EQ_I64(test, hostsim_run_for(&judgetoy_sim, LONG_STEP_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, appjudge_end(&judgetoy_judge, &judgetoy_sim), HOSTSIM_RUNNING);
    CHECK(test, judgetoy_row(APPJUDGE_TOO_MANY_EVENTS)->most >= 5);
    CHECK(test, appjudge_pressed(&judgetoy_judge, appjudge_press_at(&judgetoy_judge, 0), nothing));
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_BROKEN);
}

static void t_a_button_refused_with_a_stored_reason_is_quiet(ctest_t *test) {
    CHECK(test, judgetoy_open(&(judgetoy_plan){0}, NULL, 0));
    CHECK_EQ_I64(test, judgetoy_step("other\n"), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_TOO_MANY_EVENTS)->most, 2);
    CHECK(test, appjudge_pressed(&judgetoy_judge, appjudge_press_at(&judgetoy_judge, 0), nothing));
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_HOLDS);
}

static void t_a_line_to_the_person_is_an_answer(ctest_t *test) {
    CHECK(test, judgetoy_open(&(judgetoy_plan){0}, NULL, 0));
    CHECK(test, judgetoy_step_answered("away\n"));
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_TOO_MANY_EVENTS)->most, 1);
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_HOLDS);
    CHECK(test, judgetoy_step_answered("away\n"));
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_BROKEN);
}

static void t_a_press_of_another_person_is_no_answer(ctest_t *test) {
    const appjudge_press *press;
    CHECK(test, open_deaf(0));
    CHECK_EQ_I64(test, judgetoy_step("other\nmore\n"), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, appjudge_press_count(&judgetoy_judge), 2);
    press = appjudge_press_at(&judgetoy_judge, 1);
    CHECK(test, press != NULL && press->conn == appjudge_press_at(&judgetoy_judge, 0)->conn);
    CHECK(test, appjudge_pressed(&judgetoy_judge, press, nothing));
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_BROKEN);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->first.seq, press->seq);
}

static void t_a_visit_of_another_person_is_no_answer(ctest_t *test) {
    CHECK(test, open_deaf(0));
    CHECK(test, appjudge_begin(&judgetoy_judge, &judgetoy_sim));
    CHECK_EQ_U64(test, judgetoy_press("other\n").len, 0);
    CHECK(test, judgetoy_visit().len > 0);
    CHECK_EQ_I64(test, appjudge_end(&judgetoy_judge, &judgetoy_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_TOO_MANY_EVENTS)->most, 3);
    CHECK(test, appjudge_pressed(&judgetoy_judge, appjudge_press_at(&judgetoy_judge, 0), nothing));
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_BROKEN);
}

static void t_a_press_of_no_step_is_passed_over(ctest_t *test) {
    appjudge_press press;
    CHECK(test, open_deaf(0));
    CHECK_EQ_I64(test, judgetoy_step("other\n"), HOSTSIM_RUNNING);
    press = *appjudge_press_at(&judgetoy_judge, 0);
    press.system++;
    CHECK(test, !appjudge_pressed(&judgetoy_judge, &press, nothing));
    press.system--;
    press.seq++;
    CHECK(test, !appjudge_pressed(&judgetoy_judge, &press, nothing));
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_NEVER_LOOKED);
    press.seq--;
    CHECK(test, appjudge_begin(&judgetoy_judge, &judgetoy_sim));
    CHECK(test, !appjudge_pressed(&judgetoy_judge, &press, nothing));
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->passed_over, 3);
    CHECK(test, appjudge_press_at(&judgetoy_judge, 0) == NULL);
}

static const appjudge_row *late_call(int64_t deadline_us, const appjudge_limit *limit) {
    const judgetoy_plan plan = {.answer_after_s = 130, .deadline_us = deadline_us};
    if (!judgetoy_open(&plan, limit, limit == NULL ? 0 : 1)) return NULL;
    if (!appjudge_begin(&judgetoy_judge, &judgetoy_sim)) return NULL;
    (void)judgetoy_press("call\n");
    (void)hostsim_run_for(&judgetoy_sim, 2 * GRACE_MS);
    (void)appjudge_end(&judgetoy_judge, &judgetoy_sim);
    return judgetoy_row(APPJUDGE_NO_END);
}

static void t_a_result_may_come_two_minutes_after_the_time_limit(ctest_t *test) {
    const appjudge_limit limit = {APPJUDGE_NO_END, 121, "a slow service"};
    const appjudge_row *row = late_call(0, NULL);
    int64_t edge_us = judgetoy_view_of()->answered_us - (int64_t)GRACE_MS * MS_US;
    CHECK(test, row != NULL && row->looked == 1);
    row = late_call(edge_us, NULL);
    CHECK(test, row->state == APPJUDGE_HOLDS && row->most == 120);
    row = late_call(edge_us - 1, NULL);
    CHECK(test, row->state == APPJUDGE_BROKEN && row->first.value == 120 && row->looked == 1);
    row = late_call(edge_us - 1, &limit);
    CHECK(test, row->state == APPJUDGE_HOLDS && row->limit == 121);
}

static void wait_until(int64_t wall_ms) {
    int64_t left_ms = wall_ms - hostsim_wall_ms(&judgetoy_sim);
    (void)appjudge_begin(&judgetoy_judge, &judgetoy_sim);
    hostsim_advance(&judgetoy_sim, left_ms & INT64_MAX);
    (void)appjudge_end(&judgetoy_judge, &judgetoy_sim);
}

static void t_a_missing_result_is_judged_when_the_time_is_over(ctest_t *test) {
    const int64_t due_ms = ((int64_t)HOSTSIM_WALL_START + DEADLINE_S) * MS_US;
    const judgetoy_plan plan = {.lost_call = true, .deadline_us = due_ms * MS_US};
    CHECK(test, judgetoy_open(&plan, NULL, 0));
    CHECK_EQ_I64(test, judgetoy_step("call\n"), HOSTSIM_RUNNING);
    wait_until(due_ms + GRACE_MS);
    CHECK_EQ_I64(test, hostsim_wall_ms(&judgetoy_sim), due_ms + GRACE_MS);
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_NEVER_LOOKED);
    wait_until(due_ms + GRACE_MS + 1);
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_BROKEN);
    wait_until(due_ms + 2 * GRACE_MS);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->looked, 1);
}

static void t_a_call_the_queue_gave_up_has_ended(ctest_t *test) {
    CHECK(test, judgetoy_open(&(judgetoy_plan){.ends_by_done = true}, NULL, 0));
    CHECK_EQ_I64(test, judgetoy_step("call\n"), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->looked, 1);
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_HOLDS);
    wait_until(hostsim_wall_ms(&judgetoy_sim) + 2 * GRACE_MS);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->looked, 1);
}

static void t_a_call_is_not_late_while_its_result_was_not_read(ctest_t *test) {
    CHECK(test, judgetoy_open(&(judgetoy_plan){.answer_after_s = 3}, NULL, 0));
    CHECK_EQ_I64(test, judgetoy_step("call\n"), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_run_for(&judgetoy_sim, 2 * GRACE_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, appjudge_end(&judgetoy_judge, &judgetoy_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->looked, 0);
    CHECK_EQ_I64(test, judgetoy_step("add\n"), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->looked, 1);
    CHECK_EQ_I64(test, judgetoy_row(APPJUDGE_NO_END)->state, APPJUDGE_HOLDS);
}

static void t_what_does_not_fit_the_tables_is_passed_over(ctest_t *test) {
    static char lines[MANY * 5 + 1];
    for (uint32_t index = 0; index < MANY; index++) memcpy(lines + (size_t)index * 5u, "call\n", 5);
    CHECK(test, judgetoy_open(&(judgetoy_plan){.lost_call = true}, NULL, 0));
    CHECK_EQ_I64(test, judgetoy_step(lines), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, appjudge_press_count(&judgetoy_judge), APPJUDGE_PRESSES);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->passed_over, 2 * MANY - APPJUDGE_PRESSES - APPJUDGE_CALLS);
    wait_until(hostsim_wall_ms(&judgetoy_sim) + 2 * GRACE_MS);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->broken, APPJUDGE_CALLS);
}

CTEST_SUITE("appjudge_end",
            {"a_tick_of_the_clock_is_no_answer", t_a_tick_of_the_clock_is_no_answer},
            {"a_button_refused_with_a_stored_reason_is_quiet", t_a_button_refused_with_a_stored_reason_is_quiet},
            {"a_line_to_the_person_is_an_answer", t_a_line_to_the_person_is_an_answer},
            {"a_press_of_another_person_is_no_answer", t_a_press_of_another_person_is_no_answer},
            {"a_visit_of_another_person_is_no_answer", t_a_visit_of_another_person_is_no_answer},
            {"a_press_of_no_step_is_passed_over", t_a_press_of_no_step_is_passed_over},
            {"a_result_may_come_two_minutes_after_the_time_limit",
             t_a_result_may_come_two_minutes_after_the_time_limit},
            {"a_missing_result_is_judged_when_the_time_is_over", t_a_missing_result_is_judged_when_the_time_is_over},
            {"a_call_the_queue_gave_up_has_ended", t_a_call_the_queue_gave_up_has_ended},
            {"a_call_is_not_late_while_its_result_was_not_read",
             t_a_call_is_not_late_while_its_result_was_not_read},
            {"what_does_not_fit_the_tables_is_passed_over", t_what_does_not_fit_the_tables_is_passed_over})
