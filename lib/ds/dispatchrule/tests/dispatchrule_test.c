#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/dispatchrule/dispatchrule.h"

enum { ANY_JOB = 0x3ff, ITEM = 7, TOUCHES_TRIED = 8, WIDE = 3 };

static dispatchrule_table g_table;

static const dispatchrule_event g_event = {ITEM, DISPATCHRULE_RUN, DISPATCHRULE_LOST, CREWROLE_CODER, DISPATCHRULE_TOUCHES_NOTHING, true};
static const dispatchrule_rule g_fitting = {DISPATCHRULE_RUN, DISPATCHRULE_LOST, ANY_JOB, DISPATCHRULE_EITHER, DISPATCHRULE_EITHER,
                                            DISPATCHRULE_REPEAT};
static const dispatchrule_rule g_other = {DISPATCHRULE_RUN, DISPATCHRULE_DONE, ANY_JOB, DISPATCHRULE_EITHER, DISPATCHRULE_EITHER,
                                          DISPATCHRULE_WAKE};

static void fill(uint32_t count) {
    g_table.count = count;
    for (uint32_t index = 0; index < DISPATCHRULE_RULES_MOST; index++) g_table.rows[index] = g_other;
}

static void expect(ctest_t *test, const dispatchrule_event *event, dispatchrule_answer answer, uint32_t rule) {
    dispatchrule_decision decision = dispatchrule_decide(&g_table, event);
    CHECK_EQ_U64(test, decision.answer, answer);
    CHECK_EQ_U64(test, decision.rule, rule);
}

static void no_rule_and_two_rules_go_to_the_lead(ctest_t *test) {
    fill(DISPATCHRULE_RULES_MOST);
    expect(test, &g_event, DISPATCHRULE_LEAD, 0);
    g_table.rows[4] = g_fitting;
    expect(test, &g_event, DISPATCHRULE_REPEAT, 5);
    g_table.rows[9] = g_fitting;
    expect(test, &g_event, DISPATCHRULE_LEAD, 0);
    g_table.rows[9].answer = DISPATCHRULE_TELL;
    expect(test, &g_event, DISPATCHRULE_LEAD, 0);
    g_table.rows[20] = g_fitting;
    expect(test, &g_event, DISPATCHRULE_LEAD, 0);
}

static dispatchrule_event event_of(const dispatchrule_rule *rule) {
    dispatchrule_event event = {.what = rule->what, .state = rule->state, .touches = DISPATCHRULE_TOUCHES_NOTHING};
    uint32_t job = 0;
    while ((rule->jobs >> job & 1u) == 0) job++;
    event.job = (crewrole_job)job;
    event.item = rule->item == DISPATCHRULE_NO ? 0 : ITEM;
    event.open = rule->open != DISPATCHRULE_NO;
    return event;
}

static void expect_only_the_lead(ctest_t *test, const dispatchrule_table *table, dispatchrule_event event) {
    for (uint32_t touches = 0; touches < TOUCHES_TRIED; touches++) {
        dispatchrule_decision decision;
        if (touches == DISPATCHRULE_TOUCHES_NOTHING) continue;
        event.touches = (dispatchrule_touches)touches;
        decision = dispatchrule_decide(table, &event);
        CHECK_EQ_U64(test, decision.answer, DISPATCHRULE_LEAD);
        CHECK_EQ_U64(test, decision.rule, 0);
    }
}

static void money_rights_and_deleting_always_go_to_the_lead(ctest_t *test) {
    const dispatchrule_table *table = dispatchrule_first_table();
    CHECK(test, table->count > 0);
    for (uint32_t index = 0; index < table->count; index++) {
        dispatchrule_event event = event_of(&table->rows[index]);
        dispatchrule_decision decision = dispatchrule_decide(table, &event);
        CHECK_EQ_U64(test, decision.answer, table->rows[index].answer);
        CHECK_EQ_U64(test, decision.rule, index + 1u);
        expect_only_the_lead(test, table, event);
    }
}

static void the_last_of_32_rules_counts_and_a_longer_table_does_not(ctest_t *test) {
    fill(DISPATCHRULE_RULES_MOST);
    g_table.rows[DISPATCHRULE_RULES_MOST - 1] = g_fitting;
    expect(test, &g_event, DISPATCHRULE_REPEAT, DISPATCHRULE_RULES_MOST);
    g_table.count = DISPATCHRULE_RULES_MOST - 1;
    expect(test, &g_event, DISPATCHRULE_LEAD, 0);
    fill(DISPATCHRULE_RULES_MOST);
    g_table.rows[0] = g_fitting;
    expect(test, &g_event, DISPATCHRULE_REPEAT, 1);
    g_table.count = DISPATCHRULE_RULES_MOST + 1;
    expect(test, &g_event, DISPATCHRULE_LEAD, 0);
}

static void a_table_has_room_for_32_rules(ctest_t *test) {
    CHECK_EQ_U64(test, DISPATCHRULE_RULES_MOST, 32);
}

static void a_row_without_a_field_fits_nothing(ctest_t *test) {
    static const dispatchrule_event unknown_what = {ITEM, (dispatchrule_what)0, DISPATCHRULE_LOST, CREWROLE_CODER, DISPATCHRULE_TOUCHES_NOTHING, true};
    static const dispatchrule_event unknown_state = {ITEM, DISPATCHRULE_RUN, (dispatchrule_state)0, CREWROLE_CODER, DISPATCHRULE_TOUCHES_NOTHING, true};
    dispatchrule_rule rule = g_fitting;
    CHECK(test, dispatchrule_fits(&rule, &g_event));
    rule.jobs = 0;
    CHECK(test, !dispatchrule_fits(&rule, &g_event));
    rule = g_fitting;
    rule.item = (dispatchrule_needs)0;
    CHECK(test, !dispatchrule_fits(&rule, &g_event));
    rule = g_fitting;
    rule.open = (dispatchrule_needs)0;
    CHECK(test, !dispatchrule_fits(&rule, &g_event));
    rule = g_fitting;
    rule.what = (dispatchrule_what)0;
    CHECK(test, !dispatchrule_fits(&rule, &unknown_what));
    rule = g_fitting;
    rule.state = (dispatchrule_state)0;
    CHECK(test, !dispatchrule_fits(&rule, &unknown_state));
}

static void a_number_that_is_no_job_fits_nothing(ctest_t *test) {
    static const uint32_t numbers[WIDE] = {CREWROLE_JOBS + 1, 32, 4294967295u};
    dispatchrule_rule rule = g_fitting;
    dispatchrule_event event = g_event;
    rule.jobs = UINT32_MAX;
    for (uint32_t index = 0; index < WIDE; index++) {
        event.job = (crewrole_job)numbers[index];
        CHECK(test, !dispatchrule_fits(&rule, &event));
    }
}

static void a_rule_without_one_of_the_four_answers_goes_to_the_lead(ctest_t *test) {
    fill(1);
    g_table.rows[0] = g_fitting;
    g_table.rows[0].answer = (dispatchrule_answer)0;
    expect(test, &g_event, DISPATCHRULE_LEAD, 0);
    g_table.rows[0].answer = DISPATCHRULE_LEAD;
    expect(test, &g_event, DISPATCHRULE_LEAD, 0);
    g_table.rows[0].answer = (dispatchrule_answer)(DISPATCHRULE_LEAD + 1);
    expect(test, &g_event, DISPATCHRULE_LEAD, 0);
}

CTEST_SUITE("dispatchrule",
            {"no_rule_and_two_rules_go_to_the_lead", no_rule_and_two_rules_go_to_the_lead},
            {"money_rights_and_deleting_always_go_to_the_lead", money_rights_and_deleting_always_go_to_the_lead},
            {"the_last_of_32_rules_counts_and_a_longer_table_does_not", the_last_of_32_rules_counts_and_a_longer_table_does_not},
            {"a_table_has_room_for_32_rules", a_table_has_room_for_32_rules},
            {"a_row_without_a_field_fits_nothing", a_row_without_a_field_fits_nothing},
            {"a_number_that_is_no_job_fits_nothing", a_number_that_is_no_job_fits_nothing},
            {"a_rule_without_one_of_the_four_answers_goes_to_the_lead", a_rule_without_one_of_the_four_answers_goes_to_the_lead})
