#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/growthrule/tests/growthrule_kit.h"

static const uint64_t now_ms = 100000000;

static void gives(ctest_t *test, const growthrule_hour *hour, growthrule_verdict before, growthrule_now wanted) {
    growthrule_rule rule = growthrule_usual();
    growthrule_now now = growthrule_now_of(&rule, hour, before);
    CHECK_EQ_U64(test, now.verdict, wanted.verdict);
    CHECK_EQ_U64(test, now.dimension, wanted.dimension);
    CHECK_EQ_U64(test, now.mean_ms, wanted.mean_ms);
    CHECK_EQ_U64(test, now.jobs, wanted.jobs);
    CHECK_EQ_U64(test, now.booked_milli, 600);
}

static growthrule_now none(uint64_t jobs) {
    return (growthrule_now){.jobs = jobs, .verdict = GROWTHRULE_NO_STATEMENT, .dimension = GROWTHRULE_NO_DIMENSION};
}

static growthrule_now enough(uint64_t mean_ms, uint64_t jobs) {
    return (growthrule_now){jobs, mean_ms, GROWTHRULE_ENOUGH, GROWTHRULE_NO_DIMENSION, 0};
}

static growthrule_now too_small(uint64_t mean_ms, uint64_t jobs, growthrule_dimension dimension) {
    return (growthrule_now){jobs, mean_ms, GROWTHRULE_SHORT, dimension, 0};
}

static growthrule_job waiting_job(uint64_t age_ms) {
    return (growthrule_job){.asked_ms = now_ms - age_ms, .started_ms = GROWTHRULE_NOT_STARTED, .fits_empty = true};
}

static void t_long_waits_at_sixty_percent_are_short(ctest_t *test) {
    growthrule_hour *hour = growthrule_kit_hour(20, 90000, 0, 0);
    growthrule_kit_rows()[0].held_ms[GROWTHRULE_MEMORY] = 1200000;
    growthrule_kit_rows()[0].held_ms[GROWTHRULE_PROCESSOR] = 600000;
    gives(test, hour, GROWTHRULE_NO_STATEMENT, too_small(90000, 20, GROWTHRULE_MEMORY));
}

static void t_few_long_waits_behind_many_short_jobs_are_short(ctest_t *test) {
    growthrule_hour *hour = growthrule_kit_hour(90, 0, 10, 700000);
    gives(test, hour, GROWTHRULE_NO_STATEMENT, too_small(70000, 100, GROWTHRULE_NO_DIMENSION));
}

static void t_exactly_sixty_seconds_are_enough(ctest_t *test) {
    gives(test, growthrule_kit_hour(90, 0, 10, 600000), GROWTHRULE_NO_STATEMENT, enough(60000, 100));
    gives(test, growthrule_kit_hour(9, 60000, 1, 60001), GROWTHRULE_NO_STATEMENT, too_small(60000, 10, GROWTHRULE_NO_DIMENSION));
}

static void t_a_job_that_never_started_counts_with_its_age(ctest_t *test) {
    growthrule_hour *hour = growthrule_kit_hour(9, 0, 0, 0);
    growthrule_job job = waiting_job(700000);
    growthrule_add_job(&hour->waiting, &job, now_ms);
    gives(test, hour, GROWTHRULE_NO_STATEMENT, too_small(70000, 10, GROWTHRULE_NO_DIMENSION));
}

static void t_nine_jobs_give_no_statement(ctest_t *test) {
    growthrule_job job = waiting_job(900000);
    growthrule_hour *hour = growthrule_kit_hour(9, 900000, 0, 0);
    gives(test, hour, GROWTHRULE_NO_STATEMENT, none(9));
    hour = growthrule_kit_hour(10, 900000, 0, 0);
    gives(test, hour, GROWTHRULE_NO_STATEMENT, too_small(900000, 10, GROWTHRULE_NO_DIMENSION));
    hour = growthrule_kit_hour(5, 900000, 0, 0);
    for (uint32_t index = 0; index < 5; index++) growthrule_add_job(&hour->waiting, &job, now_ms);
    gives(test, hour, GROWTHRULE_NO_STATEMENT, too_small(900000, 10, GROWTHRULE_NO_DIMENSION));
}

static void t_a_job_that_fits_nowhere_does_not_mean_short(ctest_t *test) {
    growthrule_hour *hour = growthrule_kit_hour(12, 5000, 0, 0);
    growthrule_job job = waiting_job(90000000);
    job.held_ms[GROWTHRULE_PROCESSOR] = 90000000;
    job.fits_empty = false;
    growthrule_add_job(&hour->waiting, &job, now_ms);
    gives(test, hour, GROWTHRULE_NO_STATEMENT, enough(5000, 12));
    job.fits_empty = true;
    growthrule_add_job(&hour->waiting, &job, now_ms);
    gives(test, hour, GROWTHRULE_NO_STATEMENT, too_small(6927692, 13, GROWTHRULE_PROCESSOR));
    hour = growthrule_kit_hour(9, 900000, 0, 0);
    job = waiting_job(900000);
    job.fits_empty = false;
    growthrule_add_job(&hour->waiting, &job, now_ms);
    gives(test, hour, GROWTHRULE_NO_STATEMENT, none(9));
}

static void t_the_answer_names_the_dimension_that_holds_jobs_up(ctest_t *test) {
    static const uint64_t held[][GROWTHRULE_DIMENSIONS] = {{0, 5, 0, 0}, {5, 5, 0, 0}, {5, 6, 0, 0}, {1, 2, 4, 3}, {1, 2, 3, 4}, {0}};
    static const growthrule_dimension names[] = {GROWTHRULE_PROCESSOR, GROWTHRULE_MEMORY,  GROWTHRULE_PROCESSOR,
                                                 GROWTHRULE_DISK,      GROWTHRULE_NETWORK, GROWTHRULE_NO_DIMENSION};
    growthrule_hour *hour = growthrule_kit_hour(10, 90000, 0, 0);
    for (uint32_t row = 0; row < sizeof names / sizeof names[0]; row++) {
        for (uint32_t index = 0; index < GROWTHRULE_DIMENSIONS; index++) growthrule_kit_rows()[0].held_ms[index] = held[row][index];
        gives(test, hour, GROWTHRULE_NO_STATEMENT, too_small(90000, 10, names[row]));
    }
    hour = growthrule_kit_hour(10, 1000, 0, 0);
    growthrule_kit_rows()[0].held_ms[GROWTHRULE_MEMORY] = 9;
    gives(test, hour, GROWTHRULE_NO_STATEMENT, enough(1000, 10));
}

static void t_short_does_not_flicker_at_the_border(ctest_t *test) {
    static const uint32_t means[] = {59000, 61000, 59000, 61000, 40000, 20000, 19999, 21000, 60000, 60001, 21000};
    static const bool shorts[] = {false, true, true, true, true, true, false, false, false, true, true};
    growthrule_verdict before = GROWTHRULE_NO_STATEMENT;
    for (uint32_t index = 0; index < sizeof means / sizeof means[0]; index++) {
        growthrule_now wanted = shorts[index] ? too_small(means[index], 10, GROWTHRULE_NO_DIMENSION) : enough(means[index], 10);
        gives(test, growthrule_kit_hour(10, means[index], 0, 0), before, wanted);
        before = wanted.verdict;
    }
}

static void t_a_quiet_hour_does_not_end_a_shortage(ctest_t *test) {
    gives(test, growthrule_kit_hour(10, 61000, 0, 0), GROWTHRULE_NO_STATEMENT, too_small(61000, 10, GROWTHRULE_NO_DIMENSION));
    gives(test, growthrule_kit_hour(9, 0, 0, 0), GROWTHRULE_SHORT, none(9));
    gives(test, growthrule_kit_hour(10, 30000, 0, 0), GROWTHRULE_SHORT, too_small(30000, 10, GROWTHRULE_NO_DIMENSION));
    gives(test, growthrule_kit_hour(10, 30000, 0, 0), GROWTHRULE_FULL_SOON, enough(30000, 10));
}

static void t_an_hour_that_is_not_over_gives_no_statement(ctest_t *test) {
    growthrule_hour *hour = growthrule_kit_hour(60, 90000, 0, 0);
    hour->count = 59;
    gives(test, hour, GROWTHRULE_NO_STATEMENT, none(0));
    hour->count = 60;
    gives(test, hour, GROWTHRULE_NO_STATEMENT, too_small(90000, 60, GROWTHRULE_NO_DIMENSION));
    hour = growthrule_kit_hour(10, 1000, 0, 0);
    growthrule_kit_rows()[60] = (growthrule_waits){.jobs = 1, .wait_ms = 1000000000};
    hour->count = 61;
    gives(test, hour, GROWTHRULE_NO_STATEMENT, enough(1000, 10));
}

static void t_the_limits_are_input(ctest_t *test) {
    growthrule_rule rule = {.short_ms = 1000, .enough_ms = 500, .minutes = 30, .least_jobs = 2};
    growthrule_hour *hour = growthrule_kit_hour(0, 0, 0, 0);
    growthrule_now now;
    growthrule_kit_rows()[29] = (growthrule_waits){.jobs = 2, .wait_ms = 2001};
    hour->count = 30;
    now = growthrule_now_of(&rule, hour, GROWTHRULE_NO_STATEMENT);
    CHECK_EQ_U64(test, now.verdict, GROWTHRULE_SHORT);
    CHECK_EQ_U64(test, now.mean_ms, 1000);
    CHECK_EQ_U64(test, now.jobs, 2);
    growthrule_kit_rows()[29].wait_ms = 999;
    CHECK_EQ_U64(test, growthrule_now_of(&rule, hour, GROWTHRULE_SHORT).verdict, GROWTHRULE_ENOUGH);
    growthrule_kit_rows()[29].wait_ms = 1000;
    CHECK_EQ_U64(test, growthrule_now_of(&rule, hour, GROWTHRULE_SHORT).verdict, GROWTHRULE_SHORT);
}

static void t_a_rule_of_zeros_is_no_fault(ctest_t *test) {
    growthrule_rule rule = growthrule_usual();
    growthrule_hour hour = *growthrule_kit_hour(0, 0, 0, 0);
    growthrule_now now;
    rule.least_jobs = 0;
    CHECK_EQ_U64(test, growthrule_now_of(&rule, &hour, GROWTHRULE_NO_STATEMENT).verdict, GROWTHRULE_NO_STATEMENT);
    rule.minutes = 0;
    hour = (growthrule_hour){.waiting = {.jobs = 10, .wait_ms = 700000}};
    now = growthrule_now_of(&rule, &hour, GROWTHRULE_NO_STATEMENT);
    CHECK_EQ_U64(test, now.verdict, GROWTHRULE_SHORT);
    CHECK_EQ_U64(test, now.mean_ms, 70000);
}

static void t_the_largest_sums_stop_at_the_end(ctest_t *test) {
    static const growthrule_waits largest = {UINT64_MAX, UINT64_MAX, {UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX}};
    growthrule_hour *hour = growthrule_kit_hour(0, 0, 0, 0);
    for (uint32_t minute = 0; minute < 60; minute++) {
        growthrule_kit_rows()[minute] = largest;
        growthrule_kit_rows()[minute].jobs = 1;
    }
    gives(test, hour, GROWTHRULE_NO_STATEMENT, too_small(307445734561825860, 60, GROWTHRULE_MEMORY));
    hour->waiting = largest;
    gives(test, hour, GROWTHRULE_NO_STATEMENT, enough(1, UINT64_MAX));
}

static void t_a_start_before_the_question_is_no_wait(ctest_t *test) {
    growthrule_waits waits = {0};
    growthrule_job job = {.asked_ms = 5000, .started_ms = 4000, .fits_empty = true};
    growthrule_add_job(&waits, &job, now_ms);
    CHECK_EQ_U64(test, waits.jobs, 1);
    CHECK_EQ_U64(test, waits.wait_ms, 0);
}

CTEST_SUITE("growthrule_now",
            {"long_waits_at_sixty_percent_are_short", t_long_waits_at_sixty_percent_are_short},
            {"few_long_waits_behind_many_short_jobs_are_short", t_few_long_waits_behind_many_short_jobs_are_short},
            {"exactly_sixty_seconds_are_enough", t_exactly_sixty_seconds_are_enough},
            {"a_job_that_never_started_counts_with_its_age", t_a_job_that_never_started_counts_with_its_age},
            {"nine_jobs_give_no_statement", t_nine_jobs_give_no_statement},
            {"a_job_that_fits_nowhere_does_not_mean_short", t_a_job_that_fits_nowhere_does_not_mean_short},
            {"the_answer_names_the_dimension_that_holds_jobs_up", t_the_answer_names_the_dimension_that_holds_jobs_up},
            {"short_does_not_flicker_at_the_border", t_short_does_not_flicker_at_the_border},
            {"a_quiet_hour_does_not_end_a_shortage", t_a_quiet_hour_does_not_end_a_shortage},
            {"an_hour_that_is_not_over_gives_no_statement", t_an_hour_that_is_not_over_gives_no_statement},
            {"the_limits_are_input", t_the_limits_are_input},
            {"a_rule_of_zeros_is_no_fault", t_a_rule_of_zeros_is_no_fault},
            {"the_largest_sums_stop_at_the_end", t_the_largest_sums_stop_at_the_end},
            {"a_start_before_the_question_is_no_wait", t_a_start_before_the_question_is_no_wait})
