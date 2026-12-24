#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkrule/checkrule.h"
#include "lib/ds/checkrule/tests/checkrule_kit.h"

enum { BEGAN = CHECKRULE_KIT_BEGAN, STAGES = CHECKRULE_KIT_STAGES };

static checkrule_kit_case trial_of(uint32_t days, uint32_t catches, uint32_t false_alarms, uint32_t unsteady) {
    checkrule_kit_case given = checkrule_kit_good();
    given.facts.state = CHECKRULE_TRIAL;
    given.facts.stage = CHECKRULE_RECORD;
    given.facts.today = BEGAN + days;
    given.figures.catches = catches;
    given.figures.false_alarms = false_alarms;
    given.figures.unsteady = unsteady;
    return given;
}

static bool passes(uint32_t days, uint32_t catches, uint32_t false_alarms, uint32_t unsteady) {
    checkrule_kit_case given = trial_of(days, catches, false_alarms, unsteady);
    return checkrule_kit_moves(&given, CHECKRULE_ALWAYS, CHECKRULE_TRIAL_PASSED);
}

static bool stays(uint32_t days, uint32_t catches, uint32_t false_alarms, checkrule_reason reason) {
    checkrule_kit_case given = trial_of(days, catches, false_alarms, 0);
    return checkrule_kit_stays(&given, reason);
}

static void t_a_trial_needs_30_reds_or_30_days(ctest_t *test) {
    CHECK(test, stays(0, 29, 0, CHECKRULE_TRIAL_YOUNG));
    CHECK(test, passes(0, 30, 0, 0));
    CHECK(test, passes(0, 28, 1, 1));
    CHECK(test, stays(29, 0, 0, CHECKRULE_TRIAL_YOUNG));
    CHECK(test, passes(30, 0, 0, 0));
}

static void t_one_false_alarm_in_ten_reds_and_no_more(ctest_t *test) {
    CHECK(test, passes(0, 27, 3, 0));
    CHECK(test, stays(0, 26, 4, CHECKRULE_TRIAL_NOISY));
    CHECK(test, passes(30, 9, 1, 0));
    CHECK(test, stays(30, 8, 1, CHECKRULE_TRIAL_NOISY));
    CHECK(test, passes(30, 9, 0, 1));
    CHECK(test, !passes(30, 9, 1, 1));
    CHECK(test, !passes(30, 0, UINT32_MAX, UINT32_MAX));
    CHECK(test, passes(30, UINT32_MAX, 1, 0));
}

static void t_a_bad_trial_is_looked_at_after_60_days(ctest_t *test) {
    CHECK(test, stays(59, 26, 4, CHECKRULE_TRIAL_NOISY));
    CHECK(test, stays(60, 26, 4, CHECKRULE_LOOK_AT_IT));
    CHECK(test, stays(5000, 0, 1, CHECKRULE_LOOK_AT_IT));
    CHECK(test, passes(60, 27, 3, 0));
}

static void t_a_trial_that_never_ran_has_no_days(ctest_t *test) {
    checkrule_kit_case given = trial_of(0, 0, 0, 0);
    given.facts.today = UINT32_MAX;
    given.figures.first_day = 0;
    checkrule_kit_runs(&given, 0, 0);
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_TRIAL_YOUNG));
    checkrule_kit_runs(&given, 0, 1);
    CHECK(test, checkrule_kit_moves(&given, CHECKRULE_ALWAYS, CHECKRULE_TRIAL_PASSED));
}

static void t_a_trial_runs_on_every_edit(ctest_t *test) {
    checkrule_kit_case young = trial_of(0, 0, 0, 0);
    checkrule_kit_case good = trial_of(30, 0, 0, 0);
    CHECK_EQ_U64(test, checkrule_kit_ask(&young).share, 1000);
    CHECK_EQ_U64(test, checkrule_kit_ask(&good).share, 1000);
}

static void t_a_wide_limit_of_false_alarms_lets_all_pass(ctest_t *test) {
    checkrule_kit_case given = trial_of(0, UINT32_MAX, UINT32_MAX, 2);
    given.limits.trial_false_share = UINT32_MAX / 2 + 1;
    CHECK(test, checkrule_kit_moves(&given, CHECKRULE_ALWAYS, CHECKRULE_TRIAL_PASSED));
}

static void t_a_stage_ends_only_by_a_call_and_in_order(ctest_t *test) {
    checkrule_limits limits = checkrule_usual();
    for (uint32_t stage = 0; stage < STAGES; stage++) {
        for (uint32_t asked = 0; asked < STAGES; asked++) {
            bool next = stage >= CHECKRULE_RECORD && stage <= CHECKRULE_ADD && asked == stage + 1;
            bool follows = checkrule_stage_may_follow((checkrule_stage)stage, (checkrule_stage)asked, 5000, &limits);
            CHECK(test, follows == next);
        }
    }
}

static void t_only_the_record_lasts_30_days(ctest_t *test) {
    checkrule_limits limits = checkrule_usual();
    CHECK(test, !checkrule_stage_may_follow(CHECKRULE_RECORD, CHECKRULE_REPAIR, 29, &limits));
    CHECK(test, checkrule_stage_may_follow(CHECKRULE_RECORD, CHECKRULE_REPAIR, 30, &limits));
    CHECK(test, checkrule_stage_may_follow(CHECKRULE_REPAIR, CHECKRULE_ADD, 0, &limits));
    CHECK(test, checkrule_stage_may_follow(CHECKRULE_ADD, CHECKRULE_SWITCH, 0, &limits));
}

CTEST_SUITE("checkrule_trial",
            {"r12_a_trial_needs_30_reds_or_30_days", t_a_trial_needs_30_reds_or_30_days},
            {"r12_one_false_alarm_in_ten_reds_and_no_more", t_one_false_alarm_in_ten_reds_and_no_more},
            {"r12_a_bad_trial_is_looked_at_after_60_days", t_a_bad_trial_is_looked_at_after_60_days},
            {"r12_a_trial_that_never_ran_has_no_days", t_a_trial_that_never_ran_has_no_days},
            {"r12_a_trial_runs_on_every_edit", t_a_trial_runs_on_every_edit},
            {"r12_a_wide_limit_of_false_alarms_lets_all_pass", t_a_wide_limit_of_false_alarms_lets_all_pass},
            {"r3_a_stage_ends_only_by_a_call_and_in_order", t_a_stage_ends_only_by_a_call_and_in_order},
            {"r3_only_the_record_lasts_30_days", t_only_the_record_lasts_30_days})
