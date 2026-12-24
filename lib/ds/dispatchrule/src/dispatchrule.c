#include "lib/ds/dispatchrule/dispatchrule.h"

#include <stdbool.h>
#include <stdint.h>

static bool meets(dispatchrule_needs needs, bool given) {
    uint32_t side = given ? DISPATCHRULE_YES : DISPATCHRULE_NO;
    return ((uint32_t)needs & side) != 0;
}

static bool lists(uint32_t jobs, crewrole_job job) {
    uint32_t number = job;
    return number <= CREWROLE_JOBS && (jobs >> number & 1u) != 0;
}

bool dispatchrule_fits(const dispatchrule_rule *rule, const dispatchrule_event *event) {
    bool known = event->what != 0 && event->state != 0;
    return known && rule->what == event->what && rule->state == event->state && lists(rule->jobs, event->job) &&
           meets(rule->item, event->item != 0) && meets(rule->open, event->open);
}

static uint32_t only_rule(const dispatchrule_table *table, const dispatchrule_event *event) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < table->count; index++) {
        if (!dispatchrule_fits(&table->rows[index], event)) continue;
        if (found != 0) return 0;
        found = index + 1u;
    }
    return found;
}

dispatchrule_decision dispatchrule_decide(const dispatchrule_table *table, const dispatchrule_event *event) {
    static const dispatchrule_decision lead = {DISPATCHRULE_LEAD, 0};
    dispatchrule_decision decision = lead;
    if (table->count > DISPATCHRULE_RULES_MOST || event->touches != DISPATCHRULE_TOUCHES_NOTHING) return lead;
    decision.rule = only_rule(table, event);
    if (decision.rule == 0) return lead;
    decision.answer = table->rows[decision.rule - 1u].answer;
    return decision.answer >= DISPATCHRULE_NEXT_STEP && decision.answer <= DISPATCHRULE_TELL ? decision : lead;
}
