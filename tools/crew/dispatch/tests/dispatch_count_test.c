#include <string.h>

#include "ctest/ctest.h"
#include "tools/crew/dispatch/tests/dispatch_kit.h"

enum { RULE = 3, HALF = DISPATCH_CASES_LEAST / 2 };

static dispatch_day g_day;
static dispatch_count g_count;
static dispatchrule_table g_table;

static void start(void) {
    static const dispatchrule_rule rule = {DISPATCHRULE_CHECK, DISPATCHRULE_DONE, 0x3ff, DISPATCHRULE_EITHER, DISPATCHRULE_EITHER, DISPATCHRULE_WAKE};
    memset(&g_count, 0, sizeof g_count);
    memset(&g_table, 0, sizeof g_table);
    g_table.count = RULE;
    g_table.rows[RULE - 1] = rule;
}

static void clear_day(int32_t date, bool whole) {
    g_day.date = date;
    g_day.whole = whole;
    g_day.count = 0;
}

static void put_cases(dispatchrule_answer did, uint32_t times) {
    static const dispatchrule_event event = {7, DISPATCHRULE_CHECK, DISPATCHRULE_DONE, CREWROLE_CODER, DISPATCHRULE_TOUCHES_NOTHING, false};
    for (uint32_t time = 0; time < times; time++) g_day.rows[g_day.count++] = (dispatch_case){event, did};
}

static void add_day(ctest_t *test, int32_t date, bool whole, uint32_t same) {
    clear_day(date, whole);
    put_cases(DISPATCHRULE_WAKE, same);
    CHECK(test, dispatch_add(&g_count, &g_table, &g_day));
}

static void add_one_different(ctest_t *test, int32_t date, bool whole) {
    clear_day(date, whole);
    put_cases(DISPATCHRULE_TELL, 1);
    CHECK(test, dispatch_add(&g_count, &g_table, &g_day));
}

static void one_different_answer_blocks_the_rule(ctest_t *test) {
    start();
    add_day(test, 1, true, DISPATCH_CASES_LEAST);
    add_day(test, 2, true, DISPATCH_CASES_LEAST);
    CHECK(test, dispatch_ready(&g_count, RULE));
    add_one_different(test, 3, true);
    CHECK(test, !dispatch_ready(&g_count, RULE));
    add_day(test, 4, true, DISPATCH_CASES_LEAST);
    CHECK(test, !dispatch_ready(&g_count, RULE));
    CHECK_EQ_U64(test, g_count.rules[RULE - 1].same, 3 * DISPATCH_CASES_LEAST);
    CHECK_EQ_U64(test, g_count.rules[RULE - 1].different, 1);
}

static void a_different_answer_on_a_part_of_a_day_blocks_too(ctest_t *test) {
    start();
    add_day(test, 1, true, DISPATCH_CASES_LEAST);
    add_day(test, 2, true, DISPATCH_CASES_LEAST);
    add_one_different(test, 3, false);
    CHECK(test, !dispatch_ready(&g_count, RULE));
}

static void a_rule_needs_20_cases(ctest_t *test) {
    start();
    add_day(test, 1, true, HALF);
    add_day(test, 2, true, HALF - 1);
    CHECK(test, !dispatch_ready(&g_count, RULE));
    add_day(test, 3, true, 1);
    CHECK(test, dispatch_ready(&g_count, RULE));
    CHECK_EQ_U64(test, g_count.rules[RULE - 1].cases, DISPATCH_CASES_LEAST);
}

static void a_rule_needs_two_whole_days(ctest_t *test) {
    start();
    add_day(test, 1, true, 2 * DISPATCH_CASES_LEAST);
    CHECK(test, !dispatch_ready(&g_count, RULE));
    add_day(test, 2, false, DISPATCH_CASES_LEAST);
    CHECK(test, !dispatch_ready(&g_count, RULE));
    CHECK_EQ_U64(test, g_count.rules[RULE - 1].same, 3 * DISPATCH_CASES_LEAST);
    CHECK_EQ_U64(test, g_count.rules[RULE - 1].cases, 2 * DISPATCH_CASES_LEAST);
    add_day(test, 3, true, 0);
    CHECK(test, dispatch_ready(&g_count, RULE));
}

static void cases_of_a_part_of_a_day_do_not_count(ctest_t *test) {
    start();
    add_day(test, 1, true, HALF);
    add_day(test, 2, true, 0);
    add_day(test, 3, false, DISPATCH_CASES_LEAST);
    CHECK(test, !dispatch_ready(&g_count, RULE));
}

static void the_same_day_twice_or_an_older_one_is_refused(ctest_t *test) {
    start();
    add_day(test, -5, true, 1);
    CHECK(test, !dispatch_add(&g_count, &g_table, &g_day));
    g_day.date = -6;
    CHECK(test, !dispatch_add(&g_count, &g_table, &g_day));
    CHECK_EQ_U64(test, g_count.days, 1);
    CHECK_EQ_U64(test, g_count.events, 1);
    CHECK_EQ_U64(test, g_count.rules[RULE - 1].same, 1);
}

static void result_is(ctest_t *test, uint32_t rule, const dispatch_case *row, dispatch_result wanted) {
    CHECK_EQ_U64(test, dispatch_compare(&g_table, rule, row), wanted);
}

static void what_the_lead_got_or_nobody_wrote_down_is_not_decided(ctest_t *test) {
    dispatch_case row;
    start();
    clear_day(1, true);
    put_cases(DISPATCHRULE_WAKE, 1);
    row = g_day.rows[0];
    g_table.rows[RULE] = g_table.rows[RULE - 1];
    result_is(test, RULE, &row, DISPATCH_SAME);
    result_is(test, RULE - 1, &row, DISPATCH_NO_CASE);
    result_is(test, 0, &row, DISPATCH_NO_CASE);
    result_is(test, RULE + 1, &row, DISPATCH_NO_CASE);
    row.did = DISPATCHRULE_LEAD;
    result_is(test, RULE, &row, DISPATCH_DIFFERENT);
    row.did = (dispatchrule_answer)0;
    result_is(test, RULE, &row, DISPATCH_NOT_DECIDED);
    row.did = DISPATCHRULE_WAKE;
    row.event.touches = DISPATCHRULE_TOUCHES_MONEY;
    result_is(test, RULE, &row, DISPATCH_NOT_DECIDED);
    row.event.touches = DISPATCHRULE_TOUCHES_NOTHING;
    g_table.rows[0] = g_table.rows[RULE - 1];
    result_is(test, RULE, &row, DISPATCH_NOT_DECIDED);
    result_is(test, 1, &row, DISPATCH_NOT_DECIDED);
}

static void the_last_of_32_rules_is_counted_and_written(ctest_t *test) {
    dispatch_out out = dispatch_kit_out(0);
    start();
    g_table.count = DISPATCHRULE_RULES_MOST;
    g_table.rows[DISPATCHRULE_RULES_MOST - 1] = g_table.rows[RULE - 1];
    g_table.rows[RULE - 1] = (dispatchrule_rule){0};
    add_day(test, 1, true, HALF);
    add_day(test, 2, true, HALF);
    CHECK_EQ_U64(test, g_count.by_rule, DISPATCH_CASES_LEAST);
    CHECK_EQ_U64(test, g_count.rules[DISPATCHRULE_RULES_MOST - 1].same, DISPATCH_CASES_LEAST);
    CHECK(test, dispatch_write_count(&g_table, &g_count, &out));
    CHECK(test, strstr(dispatch_kit_written(), "\n32\tcheck\twake\t20\t0\t0\t20\tready\n") != NULL);
}

CTEST_SUITE("dispatch_count",
            {"one_different_answer_blocks_the_rule", one_different_answer_blocks_the_rule},
            {"a_different_answer_on_a_part_of_a_day_blocks_too", a_different_answer_on_a_part_of_a_day_blocks_too},
            {"a_rule_needs_20_cases", a_rule_needs_20_cases},
            {"a_rule_needs_two_whole_days", a_rule_needs_two_whole_days},
            {"cases_of_a_part_of_a_day_do_not_count", cases_of_a_part_of_a_day_do_not_count},
            {"the_same_day_twice_or_an_older_one_is_refused", the_same_day_twice_or_an_older_one_is_refused},
            {"what_the_lead_got_or_nobody_wrote_down_is_not_decided", what_the_lead_got_or_nobody_wrote_down_is_not_decided},
            {"the_last_of_32_rules_is_counted_and_written", the_last_of_32_rules_is_counted_and_written})
