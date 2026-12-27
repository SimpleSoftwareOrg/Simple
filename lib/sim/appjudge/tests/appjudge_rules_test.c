#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/appjudge/tests/appjudge_toy.h"

static void only(ctest_t *test, const judgetoy_plan *plan, appjudge_rule wanted) {
    CHECK(test, judgetoy_session(plan));
    for (uint32_t rule = 0; rule < APPJUDGE_RULES; rule++) {
        CHECK(test, judgetoy_row(rule)->looked > 0);
        CHECK_EQ_U64(test, judgetoy_row(rule)->passed_over, 0);
        CHECK_EQ_I64(test, judgetoy_row(rule)->state, rule == wanted ? APPJUDGE_BROKEN : APPJUDGE_HOLDS);
    }
    CHECK_EQ_U64(test, appjudge_broken(&judgetoy_judge), wanted == APPJUDGE_RULES ? 0 : 1);
}

static void t_the_good_app_is_quiet_under_every_judge(ctest_t *test) {
    only(test, &(judgetoy_plan){0}, APPJUDGE_RULES);
}

static void t_an_app_that_owes_work_for_minutes_is_never_quiet(ctest_t *test) {
    only(test, &(judgetoy_plan){.owed_s = 640}, APPJUDGE_NEVER_QUIET);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NEVER_QUIET)->first.step, 1);
}

static void t_a_step_with_a_burst_has_too_many_events(ctest_t *test) {
    only(test, &(judgetoy_plan){.chains = 40}, APPJUDGE_TOO_MANY_EVENTS);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_TOO_MANY_EVENTS)->first.value, 2 + 40 + 40 * JUDGETOY_LINKS);
}

static void t_an_app_that_wakes_all_the_time_is_busy_at_rest(ctest_t *test) {
    only(test, &(judgetoy_plan){.wake_s = 10}, APPJUDGE_BUSY_AT_REST);
}

static void t_a_screen_that_keeps_every_trip_grows(ctest_t *test) {
    only(test, &(judgetoy_plan){.grows = true}, APPJUDGE_GROWS);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_GROWS)->first.value, 20);
}

static void t_a_number_from_outside_the_log_is_another_replay(ctest_t *test) {
    only(test, &(judgetoy_plan){.odd_record = true}, APPJUDGE_OTHER_REPLAY);
    CHECK_EQ_STR(test, judgetoy_row(APPJUDGE_OTHER_REPLAY)->first.what, "record");
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_OTHER_REPLAY)->first.system, 0);
    CHECK(test, judgetoy_row(APPJUDGE_OTHER_REPLAY)->first.seq > 0);
}

static void t_a_state_from_outside_the_log_is_another_replay(ctest_t *test) {
    only(test, &(judgetoy_plan){.odd_state = true}, APPJUDGE_OTHER_REPLAY);
    CHECK_EQ_STR(test, judgetoy_row(APPJUDGE_OTHER_REPLAY)->first.what, "toy.view");
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_OTHER_REPLAY)->first.system, 0);
}

static void t_a_screen_from_memory_is_another_after_a_stop_and_after_a_crash(ctest_t *test) {
    only(test, &(judgetoy_plan){.odd_screen = true}, APPJUDGE_OTHER_AFTER_RESTART);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_OTHER_AFTER_RESTART)->looked, 2);
}

static void t_a_call_without_a_result_has_no_end(ctest_t *test) {
    only(test, &(judgetoy_plan){.lost_call = true}, APPJUDGE_NO_END);
    CHECK_EQ_STR(test, judgetoy_row(APPJUDGE_NO_END)->first.what, "call");
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->broken, 1);
}

static void t_a_button_that_nobody_handles_is_found(ctest_t *test) {
    only(test, &(judgetoy_plan){.deaf = true}, APPJUDGE_NO_END);
    CHECK_EQ_STR(test, judgetoy_row(APPJUDGE_NO_END)->first.what, "press");
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->first.step, 2);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->broken, 1);
}

static void t_a_named_person_who_comes_is_no_answer(ctest_t *test) {
    CHECK(test, judgetoy_open(&(judgetoy_plan){.names_person = true}, NULL, 0));
    CHECK(test, appjudge_begin(&judgetoy_judge, &judgetoy_sim));
    (void)judgetoy_guest_comes();
    CHECK_EQ_I64(test, appjudge_end(&judgetoy_judge, &judgetoy_sim), HOSTSIM_RUNNING);
    CHECK(test, judgetoy_judge.records > 0);
    CHECK_EQ_U64(test, judgetoy_judge.others, 0);
}

static void t_the_same_run_gives_the_same_verdicts(ctest_t *test) {
    static appjudge_row before[APPJUDGE_RULES];
    const judgetoy_plan plan = {.chains = 40, .wake_s = 10, .odd_state = true, .deaf = true};
    CHECK(test, judgetoy_session(&plan));
    memcpy(before, judgetoy_judge.rows, sizeof before);
    CHECK_EQ_U64(test, appjudge_broken(&judgetoy_judge), 4);
    CHECK(test, judgetoy_session(&plan));
    CHECK_EQ_MEM(test, before, sizeof before, judgetoy_judge.rows, sizeof judgetoy_judge.rows);
}

CTEST_SUITE("appjudge_rules",
            {"the_good_app_is_quiet_under_every_judge", t_the_good_app_is_quiet_under_every_judge},
            {"an_app_that_owes_work_for_minutes_is_never_quiet", t_an_app_that_owes_work_for_minutes_is_never_quiet},
            {"a_step_with_a_burst_has_too_many_events", t_a_step_with_a_burst_has_too_many_events},
            {"an_app_that_wakes_all_the_time_is_busy_at_rest", t_an_app_that_wakes_all_the_time_is_busy_at_rest},
            {"a_screen_that_keeps_every_trip_grows", t_a_screen_that_keeps_every_trip_grows},
            {"a_number_from_outside_the_log_is_another_replay", t_a_number_from_outside_the_log_is_another_replay},
            {"a_state_from_outside_the_log_is_another_replay", t_a_state_from_outside_the_log_is_another_replay},
            {"a_screen_from_memory_is_another_after_a_stop_and_after_a_crash",
             t_a_screen_from_memory_is_another_after_a_stop_and_after_a_crash},
            {"a_call_without_a_result_has_no_end", t_a_call_without_a_result_has_no_end},
            {"a_button_that_nobody_handles_is_found", t_a_button_that_nobody_handles_is_found},
            {"a_named_person_who_comes_is_no_answer", t_a_named_person_who_comes_is_no_answer},
            {"the_same_run_gives_the_same_verdicts", t_the_same_run_gives_the_same_verdicts})
