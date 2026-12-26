#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/dispatchrule/dispatchrule.h"

enum { RULES = 12, WHATS = 11, STATES = 6, JOBS = 11, SIDES = 2, EVENTS = WHATS * STATES * JOBS * SIDES * SIDES, ITEM = 7 };

typedef struct wanted_row {
    dispatchrule_what what;
    dispatchrule_state state;
    const char *jobs;
    const char *item;
    const char *open;
    dispatchrule_answer answer;
} wanted_row;

static const wanted_row g_wanted[RULES] = {
    {DISPATCHRULE_RUN, DISPATCHRULE_DONE, "....x......", ".x", "x.", DISPATCHRULE_NEXT_STEP},
    {DISPATCHRULE_RUN, DISPATCHRULE_DONE, ".....x.....", ".x", "x.", DISPATCHRULE_NEXT_STEP},
    {DISPATCHRULE_CHECK, DISPATCHRULE_DONE, "....x.x....", ".x", "x.", DISPATCHRULE_NEXT_STEP},
    {DISPATCHRULE_RUN, DISPATCHRULE_LOST, ".xxxxxxx...", ".x", "xx", DISPATCHRULE_REPEAT},
    {DISPATCHRULE_CHECK, DISPATCHRULE_LOST, "....x.x....", ".x", "xx", DISPATCHRULE_REPEAT},
    {DISPATCHRULE_LANDING, DISPATCHRULE_LOST, "....x.x....", ".x", "xx", DISPATCHRULE_REPEAT},
    {DISPATCHRULE_LANDING, DISPATCHRULE_DONE, "....x.x....", ".x", ".x", DISPATCHRULE_WAKE},
    {DISPATCHRULE_LANDING, DISPATCHRULE_DONE, "....x.x....", ".x", "x.", DISPATCHRULE_TELL},
    {DISPATCHRULE_ANSWERED, DISPATCHRULE_DONE, ".xxxxxxxxx.", "xx", ".x", DISPATCHRULE_WAKE},
    {DISPATCHRULE_LIMIT, DISPATCHRULE_DONE, "x..........", "x.", ".x", DISPATCHRULE_WAKE},
    {DISPATCHRULE_PLACE, DISPATCHRULE_DONE, "xxxxxxxxxx.", "xx", ".x", DISPATCHRULE_WAKE},
    {DISPATCHRULE_INTERFACE, DISPATCHRULE_DONE, "....x.x....", ".x", "xx", DISPATCHRULE_TELL},
};

static dispatchrule_event event_at(uint32_t number) {
    dispatchrule_event event = {.touches = DISPATCHRULE_TOUCHES_NOTHING};
    event.open = number % SIDES == 1;
    number /= SIDES;
    event.item = number % SIDES * ITEM;
    number /= SIDES;
    event.job = (crewrole_job)(number % JOBS);
    number /= JOBS;
    event.state = (dispatchrule_state)(number % STATES);
    event.what = (dispatchrule_what)(number / STATES);
    return event;
}

static bool wanted_fits(const wanted_row *row, const dispatchrule_event *event) {
    return row->what == event->what && row->state == event->state && row->jobs[event->job] == 'x' &&
           row->item[event->item != 0 ? 1 : 0] == 'x' && row->open[event->open ? 1 : 0] == 'x';
}

static dispatchrule_decision wanted_for(const dispatchrule_event *event) {
    dispatchrule_decision wanted = {DISPATCHRULE_LEAD, 0};
    for (uint32_t index = 0; index < RULES; index++) {
        if (wanted_fits(&g_wanted[index], event)) wanted = (dispatchrule_decision){g_wanted[index].answer, index + 1u};
    }
    return wanted;
}

static void every_event_gets_the_answer_of_the_table(ctest_t *test) {
    for (uint32_t number = 0; number < EVENTS; number++) {
        dispatchrule_event event = event_at(number);
        dispatchrule_decision wanted = wanted_for(&event);
        dispatchrule_decision decision = dispatchrule_decide(dispatchrule_first_table(), &event);
        CHECK_EQ_U64(test, decision.answer, wanted.answer);
        CHECK_EQ_U64(test, decision.rule, wanted.rule);
    }
}

static void no_event_fits_two_rules_of_the_table(ctest_t *test) {
    const dispatchrule_table *table = dispatchrule_first_table();
    CHECK_EQ_U64(test, table->count, RULES);
    for (uint32_t number = 0; number < EVENTS; number++) {
        dispatchrule_event event = event_at(number);
        uint32_t fitting = 0;
        for (uint32_t index = 0; index < table->count; index++) fitting += dispatchrule_fits(&table->rows[index], &event) ? 1u : 0u;
        CHECK(test, fitting <= 1);
    }
}

static void a_failure_and_a_second_loss_are_for_the_lead(ctest_t *test) {
    for (uint32_t number = 0; number < EVENTS; number++) {
        dispatchrule_event event = event_at(number);
        if (event.state != DISPATCHRULE_FAILED && event.state != DISPATCHRULE_LOST_AGAIN) continue;
        CHECK_EQ_U64(test, dispatchrule_decide(dispatchrule_first_table(), &event).answer, DISPATCHRULE_LEAD);
    }
}

CTEST_SUITE("dispatchrule_rows",
            {"every_event_gets_the_answer_of_the_table", every_event_gets_the_answer_of_the_table},
            {"no_event_fits_two_rules_of_the_table", no_event_fits_two_rules_of_the_table},
            {"a_failure_and_a_second_loss_are_for_the_lead", a_failure_and_a_second_loss_are_for_the_lead})
