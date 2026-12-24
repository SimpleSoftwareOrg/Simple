#include "tools/crew/dispatch/dispatch_count.h"

dispatch_result dispatch_compare(const dispatchrule_table *table, uint32_t rule, const dispatch_case *row) {
    if (rule == 0 || rule > table->count || rule > DISPATCHRULE_RULES_MOST) return DISPATCH_NO_CASE;
    if (!dispatchrule_fits(&table->rows[rule - 1u], &row->event)) return DISPATCH_NO_CASE;
    if (row->did == 0 || dispatchrule_decide(table, &row->event).rule != rule) return DISPATCH_NOT_DECIDED;
    return table->rows[rule - 1u].answer == row->did ? DISPATCH_SAME : DISPATCH_DIFFERENT;
}

static void add_case(dispatch_score *score, dispatch_result result, bool whole) {
    bool decided = result == DISPATCH_SAME || result == DISPATCH_DIFFERENT;
    score->same += result == DISPATCH_SAME ? 1u : 0u;
    score->different += result == DISPATCH_DIFFERENT ? 1u : 0u;
    score->not_decided += result == DISPATCH_NOT_DECIDED ? 1u : 0u;
    score->cases += decided && whole ? 1u : 0u;
}

bool dispatch_add(dispatch_count *count, const dispatchrule_table *table, const dispatch_day *day) {
    if (count->days > 0 && day->date <= count->latest) return false;
    count->latest = day->date;
    count->days++;
    count->whole_days += day->whole ? 1u : 0u;
    count->events += day->count;
    for (uint32_t index = 0; index < day->count; index++) {
        const dispatch_case *row = &day->rows[index];
        count->by_rule += dispatchrule_decide(table, &row->event).rule != 0 ? 1u : 0u;
        for (uint32_t rule = 1; rule <= DISPATCHRULE_RULES_MOST; rule++) {
            add_case(&count->rules[rule - 1u], dispatch_compare(table, rule, row), day->whole);
        }
    }
    return true;
}

bool dispatch_ready(const dispatch_count *count, uint32_t rule) {
    const dispatch_score *score = &count->rules[rule - 1u];
    return score->different == 0 && score->cases >= DISPATCH_CASES_LEAST && count->whole_days >= DISPATCH_WHOLE_DAYS_LEAST;
}
