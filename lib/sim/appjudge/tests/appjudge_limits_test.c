#include "ctest/ctest.h"
#include "lib/sim/appjudge/tests/appjudge_toy.h"

static const judgetoy_plan good = {0};

static bool takes(const appjudge_limit *limits, uint32_t count) {
    static appjudge judge;
    appjudge_config config = {.application = judgetoy_application(), .limits = limits, .limit_count = count};
    return appjudge_init(&judge, &config);
}

static bool open_with(const judgetoy_plan *plan, appjudge_rule rule, uint32_t most) {
    const appjudge_limit limit = {rule, most, "measured by the test"};
    return judgetoy_open(plan, &limit, 1);
}

static appjudge_state state_of(appjudge_rule rule) {
    return judgetoy_row(rule)->state;
}

static uint64_t most_of(appjudge_rule rule) {
    return judgetoy_row(rule)->most;
}

static void t_an_app_may_raise_its_limit_with_a_reason(ctest_t *test) {
    const judgetoy_plan plan = {.wake_s = 10};
    const appjudge_limit limit = {APPJUDGE_BUSY_AT_REST, 1000, "asks a queue every ten seconds"};
    CHECK(test, judgetoy_open(&plan, NULL, 0));
    CHECK_EQ_I64(test, appjudge_rest(&judgetoy_judge, &judgetoy_sim), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, state_of(APPJUDGE_BUSY_AT_REST), APPJUDGE_BROKEN);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_BUSY_AT_REST)->limit, 200);
    CHECK(test, judgetoy_row(APPJUDGE_BUSY_AT_REST)->reason == NULL);
    CHECK(test, judgetoy_open(&plan, &limit, 1));
    CHECK_EQ_I64(test, appjudge_rest(&judgetoy_judge, &judgetoy_sim), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, state_of(APPJUDGE_BUSY_AT_REST), APPJUDGE_HOLDS);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_BUSY_AT_REST)->limit, 1000);
    CHECK_EQ_STR(test, judgetoy_row(APPJUDGE_BUSY_AT_REST)->reason, limit.reason);
}

static void t_an_empty_reason_is_refused(ctest_t *test) {
    CHECK(test, takes(&(appjudge_limit){APPJUDGE_GROWS, 30, "keeps thirty lines"}, 1));
    CHECK(test, !takes(&(appjudge_limit){APPJUDGE_GROWS, 30, ""}, 1));
    CHECK(test, !takes(&(appjudge_limit){APPJUDGE_GROWS, 30, " \t"}, 1));
    CHECK(test, !takes(&(appjudge_limit){APPJUDGE_GROWS, 30, NULL}, 1));
}

static void t_a_limit_that_means_nothing_is_refused(ctest_t *test) {
    const appjudge_limit twice[] = {{APPJUDGE_GROWS, 30, "first"}, {APPJUDGE_GROWS, 40, "second"}};
    const appjudge_limit both[] = {{APPJUDGE_GROWS, 30, "first"}, {APPJUDGE_NO_END, 40, "second"}};
    CHECK(test, !takes(&(appjudge_limit){APPJUDGE_GROWS, 0, "none"}, 1));
    CHECK(test, !takes(&(appjudge_limit){APPJUDGE_RULES, 30, "no such rule"}, 1));
    CHECK(test, !takes(&(appjudge_limit){APPJUDGE_OTHER_REPLAY, 30, "has no number"}, 1));
    CHECK(test, !takes(&(appjudge_limit){APPJUDGE_OTHER_AFTER_RESTART, 30, "has no number"}, 1));
    CHECK(test, !takes(twice, 2));
    CHECK(test, takes(both, 2));
    CHECK(test, !takes(NULL, 1));
    CHECK(test, takes(NULL, 0));
}

static void t_every_limit_starts_where_the_table_says(ctest_t *test) {
    CHECK(test, judgetoy_open(&good, NULL, 0));
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NEVER_QUIET)->limit, 600);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_TOO_MANY_EVENTS)->limit, 2000);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_BUSY_AT_REST)->limit, 200);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_GROWS)->limit, 20);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_NO_END)->limit, 120);
    CHECK(test, judgetoy_row(APPJUDGE_RULES) == NULL);
}

static appjudge_state step_under(const judgetoy_plan *plan, appjudge_rule rule, uint32_t most) {
    if (!open_with(plan, rule, most)) return APPJUDGE_NEVER_LOOKED;
    (void)judgetoy_step("add\n");
    return state_of(rule);
}

static void t_a_step_may_store_as_many_records_as_the_limit(ctest_t *test) {
    const judgetoy_plan plan = {.chains = 3};
    const uint32_t stored = 2 + 3 + 3 * JUDGETOY_LINKS;
    CHECK_EQ_I64(test, step_under(&plan, APPJUDGE_TOO_MANY_EVENTS, stored), APPJUDGE_HOLDS);
    CHECK_EQ_U64(test, most_of(APPJUDGE_TOO_MANY_EVENTS), stored);
    CHECK_EQ_I64(test, step_under(&plan, APPJUDGE_TOO_MANY_EVENTS, stored - 1), APPJUDGE_BROKEN);
}

static appjudge_state rest_under(const judgetoy_plan *plan, uint32_t most) {
    if (!open_with(plan, APPJUDGE_BUSY_AT_REST, most)) return APPJUDGE_NEVER_LOOKED;
    (void)appjudge_rest(&judgetoy_judge, &judgetoy_sim);
    return state_of(APPJUDGE_BUSY_AT_REST);
}

static void t_an_hour_may_store_as_many_records_as_the_limit(ctest_t *test) {
    const judgetoy_plan plan = {.wake_s = 60};
    CHECK_EQ_I64(test, rest_under(&plan, 120), APPJUDGE_HOLDS);
    CHECK_EQ_U64(test, most_of(APPJUDGE_BUSY_AT_REST), 120);
    CHECK_EQ_I64(test, rest_under(&plan, 119), APPJUDGE_BROKEN);
}

static void t_a_step_may_take_as_long_as_the_limit(ctest_t *test) {
    const judgetoy_plan plan = {.owed_s = 30};
    CHECK_EQ_I64(test, step_under(&plan, APPJUDGE_NEVER_QUIET, 40), APPJUDGE_HOLDS);
    CHECK_EQ_I64(test, step_under(&plan, APPJUDGE_NEVER_QUIET, 20), APPJUDGE_BROKEN);
    CHECK_EQ_I64(test, step_under(&(judgetoy_plan){.owed_s = 700}, APPJUDGE_NEVER_QUIET, 900), APPJUDGE_HOLDS);
    CHECK(test, most_of(APPJUDGE_NEVER_QUIET) > 600);
    CHECK_EQ_I64(test, step_under(&(judgetoy_plan){.owed_s = 1500}, APPJUDGE_NEVER_QUIET, 900), APPJUDGE_BROKEN);
}

static void t_a_screen_that_stops_growing_in_time_holds(ctest_t *test) {
    const judgetoy_plan plan = {.grows = true};
    CHECK(test, open_with(&plan, APPJUDGE_GROWS, 4) && judgetoy_rounds(4));
    CHECK_EQ_I64(test, state_of(APPJUDGE_GROWS), APPJUDGE_BROKEN);
    CHECK(test, open_with(&plan, APPJUDGE_GROWS, 4) && judgetoy_rounds(3));
    CHECK_EQ_I64(test, state_of(APPJUDGE_GROWS), APPJUDGE_NEVER_LOOKED);
    CHECK(test, appjudge_round(&judgetoy_judge, judgetoy_drawn()));
    CHECK_EQ_I64(test, state_of(APPJUDGE_GROWS), APPJUDGE_HOLDS);
    CHECK(test, !appjudge_round(&judgetoy_judge, judgetoy_drawn()));
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_GROWS)->looked, 1);
}

static void t_rounds_that_were_given_up_are_told(ctest_t *test) {
    CHECK(test, open_with(&good, APPJUDGE_GROWS, 4) && judgetoy_rounds(3));
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_GROWS)->passed_over, 0);
    CHECK(test, judgetoy_rounds(4));
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_GROWS)->passed_over, 1);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_GROWS)->looked, 1);
}

static void t_a_judge_that_never_judged_is_told(ctest_t *test) {
    CHECK(test, judgetoy_open(&good, NULL, 0));
    for (uint32_t rule = 0; rule < APPJUDGE_RULES; rule++) CHECK_EQ_I64(test, state_of(rule), APPJUDGE_NEVER_LOOKED);
    CHECK_EQ_I64(test, judgetoy_step("add\n"), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, state_of(APPJUDGE_NEVER_QUIET), APPJUDGE_HOLDS);
    CHECK_EQ_I64(test, state_of(APPJUDGE_TOO_MANY_EVENTS), APPJUDGE_HOLDS);
    CHECK_EQ_U64(test, judgetoy_row(APPJUDGE_TOO_MANY_EVENTS)->looked, 1);
    for (uint32_t rule = APPJUDGE_BUSY_AT_REST; rule < APPJUDGE_RULES; rule++) {
        CHECK_EQ_I64(test, state_of(rule), APPJUDGE_NEVER_LOOKED);
        CHECK_EQ_U64(test, judgetoy_row(rule)->looked, 0);
    }
    CHECK_EQ_U64(test, appjudge_broken(&judgetoy_judge), 0);
}

CTEST_SUITE("appjudge_limits",
            {"an_app_may_raise_its_limit_with_a_reason", t_an_app_may_raise_its_limit_with_a_reason},
            {"an_empty_reason_is_refused", t_an_empty_reason_is_refused},
            {"a_limit_that_means_nothing_is_refused", t_a_limit_that_means_nothing_is_refused},
            {"every_limit_starts_where_the_table_says", t_every_limit_starts_where_the_table_says},
            {"a_step_may_store_as_many_records_as_the_limit", t_a_step_may_store_as_many_records_as_the_limit},
            {"an_hour_may_store_as_many_records_as_the_limit", t_an_hour_may_store_as_many_records_as_the_limit},
            {"a_step_may_take_as_long_as_the_limit", t_a_step_may_take_as_long_as_the_limit},
            {"a_screen_that_stops_growing_in_time_holds", t_a_screen_that_stops_growing_in_time_holds},
            {"rounds_that_were_given_up_are_told", t_rounds_that_were_given_up_are_told},
            {"a_judge_that_never_judged_is_told", t_a_judge_that_never_judged_is_told})
