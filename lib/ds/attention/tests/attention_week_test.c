#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/attention/tests/attention_kit.h"

enum { FIRST = 100 };

static attention g_person;

static bool pass_to(uint32_t day) {
    attention_sign sign = attention_kit_sign((attention_kit_step){day, 0, ATTENTION_TIME, 0});
    return attention_add(&g_person, &sign);
}

static bool spend_days(uint32_t day, uint32_t count, attention_spent spent) {
    bool taken = true;
    for (uint32_t index = 0; index < count; index++) {
        bool now = attention_kit_spend(&g_person, day + index, spent);
        taken = taken && now;
    }
    return taken;
}

static void begin(ctest_t *test, uint32_t count, attention_spent spent) {
    memset(&g_person, 0, sizeof g_person);
    CHECK(test, spend_days(FIRST, count, spent));
}

static void more(ctest_t *test, uint32_t count, attention_spent spent) {
    CHECK(test, spend_days(g_person.day + 1, count, spent));
}

static attention_report usual_week(void) {
    attention_rule rule = attention_usual();
    return attention_week(&rule, &g_person);
}

static attention_report week_after(ctest_t *test) {
    CHECK(test, pass_to(g_person.day + 1));
    return usual_week();
}

static void check_figures(ctest_t *test, attention_report got, attention_report want) {
    CHECK_EQ_U64(test, got.seconds, want.seconds);
    CHECK_EQ_U64(test, got.mean_s, want.mean_s);
    CHECK_EQ_U64(test, got.decisions, want.decisions);
    CHECK_EQ_U64(test, got.days, want.days);
    CHECK_EQ_U64(test, got.busy_days, want.busy_days);
    CHECK_EQ_U64(test, got.load, want.load);
    CHECK_EQ_U64(test, got.is_queue, want.is_queue);
}

static void t_eighty_five_minutes_exactly_are_not_above_the_limit(ctest_t *test) {
    begin(test, 7, (attention_spent){5100, 0});
    check_figures(test, week_after(test), (attention_report){35700, 5100, 0, 7, 0, ATTENTION_ABOVE_TARGET, false});
    begin(test, 6, (attention_spent){5100, 0});
    more(test, 1, (attention_spent){5101, 0});
    check_figures(test, week_after(test), (attention_report){35701, 5100, 0, 7, 0, ATTENTION_ABOVE_LIMIT, false});
}

static void t_sixty_minutes_exactly_are_the_target(ctest_t *test) {
    begin(test, 7, (attention_spent){3600, 0});
    check_figures(test, week_after(test), (attention_report){25200, 3600, 0, 7, 0, ATTENTION_FITS, false});
    begin(test, 1, (attention_spent){3601, 0});
    more(test, 6, (attention_spent){3600, 0});
    check_figures(test, week_after(test), (attention_report){25201, 3600, 0, 7, 0, ATTENTION_ABOVE_TARGET, false});
}

static void t_nine_decisions_on_five_of_seven_days_is_a_finding(ctest_t *test) {
    begin(test, 5, (attention_spent){60, 9});
    more(test, 2, (attention_spent){60, 0});
    check_figures(test, week_after(test), (attention_report){420, 60, 45, 7, 5, ATTENTION_FITS, true});
    begin(test, 1, (attention_spent){60, 0});
    more(test, 1, (attention_spent){60, 9});
    more(test, 1, (attention_spent){60, 0});
    more(test, 4, (attention_spent){60, 9});
    check_figures(test, week_after(test), (attention_report){420, 60, 45, 7, 5, ATTENTION_FITS, true});
    begin(test, 5, (attention_spent){60, 9});
    check_figures(test, week_after(test), (attention_report){300, 60, 45, 5, 5, ATTENTION_FITS, true});
}

static void t_eight_decisions_or_four_days_are_none(ctest_t *test) {
    begin(test, 4, (attention_spent){60, 9});
    more(test, 3, (attention_spent){60, 8});
    check_figures(test, week_after(test), (attention_report){420, 60, 60, 7, 4, ATTENTION_FITS, false});
    begin(test, 7, (attention_spent){60, 8});
    check_figures(test, week_after(test), (attention_report){420, 60, 56, 7, 0, ATTENTION_FITS, false});
}

static void t_a_day_without_a_look_counts_as_zero(ctest_t *test) {
    begin(test, 1, (attention_spent){8400, 0});
    CHECK(test, pass_to(FIRST + 3));
    check_figures(test, usual_week(), (attention_report){8400, 2800, 0, 3, 0, ATTENTION_FITS, false});
}

static void t_under_three_days_there_is_no_finding(ctest_t *test) {
    attention_rule rule = attention_usual();
    attention_report none = {20000, 10000, 40, 2, 2, ATTENTION_TOO_FEW_DAYS, false};
    begin(test, 2, (attention_spent){10000, 20});
    check_figures(test, week_after(test), none);
    rule.busy_days = 1;
    check_figures(test, attention_week(&rule, &g_person), none);
    begin(test, 3, (attention_spent){10000, 20});
    check_figures(test, week_after(test), (attention_report){30000, 10000, 60, 3, 3, ATTENTION_ABOVE_LIMIT, false});
}

static void t_today_does_not_count_yet(ctest_t *test) {
    begin(test, 3, (attention_spent){1000, 0});
    more(test, 1, (attention_spent){20000, 9});
    check_figures(test, usual_week(), (attention_report){3000, 1000, 0, 3, 0, ATTENTION_FITS, false});
}

static void t_only_the_last_seven_days_count(ctest_t *test) {
    begin(test, 1, (attention_spent){20000, 0});
    more(test, 7, (attention_spent){1000, 0});
    check_figures(test, week_after(test), (attention_report){7000, 1000, 0, 7, 0, ATTENTION_FITS, false});
    begin(test, 1, (attention_spent){20000, 0});
    more(test, 6, (attention_spent){1000, 0});
    check_figures(test, week_after(test), (attention_report){26000, 3714, 0, 7, 0, ATTENTION_ABOVE_TARGET, false});
}

static void t_days_before_the_first_look_do_not_count(ctest_t *test) {
    memset(&g_person, 0, sizeof g_person);
    check_figures(test, usual_week(), (attention_report){0});
    for (uint32_t day = 90; day < FIRST; day++) CHECK(test, pass_to(day));
    CHECK(test, spend_days(FIRST, 2, (attention_spent){6000, 0}));
    check_figures(test, week_after(test), (attention_report){12000, 6000, 0, 2, 0, ATTENTION_TOO_FEW_DAYS, false});
}

static void t_the_findings_are_input(ctest_t *test) {
    const attention_rule rule = {UINT32_MAX, UINT32_MAX, UINT32_MAX, 0, 0};
    begin(test, 3, (attention_spent){5000, 0});
    CHECK(test, pass_to(FIRST + 3));
    check_figures(test, attention_week(&rule, &g_person), (attention_report){15000, 5000, 0, 3, 0, ATTENTION_FITS, true});
}

static void t_the_smallest_limits(ctest_t *test) {
    const attention_rule none = {0, 0, 0, 1, 0};
    const attention_rule one = {0, 1, 0, 1, 1};
    begin(test, 1, (attention_spent){1, 1});
    CHECK(test, pass_to(FIRST + 1));
    check_figures(test, attention_week(&none, &g_person), (attention_report){1, 1, 1, 1, 1, ATTENTION_ABOVE_LIMIT, true});
    check_figures(test, attention_week(&one, &g_person), (attention_report){1, 1, 1, 1, 1, ATTENTION_ABOVE_TARGET, true});
}

CTEST_SUITE("attention_week",
            {"eighty_five_minutes_exactly_are_not_above_the_limit", t_eighty_five_minutes_exactly_are_not_above_the_limit},
            {"sixty_minutes_exactly_are_the_target", t_sixty_minutes_exactly_are_the_target},
            {"nine_decisions_on_five_of_seven_days_is_a_finding", t_nine_decisions_on_five_of_seven_days_is_a_finding},
            {"eight_decisions_or_four_days_are_none", t_eight_decisions_or_four_days_are_none},
            {"a_day_without_a_look_counts_as_zero", t_a_day_without_a_look_counts_as_zero},
            {"under_three_days_there_is_no_finding", t_under_three_days_there_is_no_finding},
            {"today_does_not_count_yet", t_today_does_not_count_yet},
            {"only_the_last_seven_days_count", t_only_the_last_seven_days_count},
            {"days_before_the_first_look_do_not_count", t_days_before_the_first_look_do_not_count},
            {"the_findings_are_input", t_the_findings_are_input},
            {"the_smallest_limits", t_the_smallest_limits})
