#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/relguard/relguard.h"
#include "lib/ds/relguard/src/relguard_internal.h"

relguard_rule relguard_usual(void) {
    static const relguard_rule usual = {
        .late_least_ns = 50000000, .hold_after_ns = 2000000000, .stop_after_ns = 10000000000,
        .different_from = 1, .missing_from = 20,
        .late_factor = 400, .late_last = RELGUARD_TIMES,
        .slow_factor = 400, .slow_least = 200, .slow_last = RELGUARD_TIMES,
        .worse_factor = 200, .worse_cases = 5, .worse_total = 200, .worse_apart = 16,
        .judged_factor = 120, .judged_cases = 5, .judged_total = 200, .judged_apart = 9,
    };
    return usual;
}

static uint32_t between(uint32_t value, uint32_t most) {
    uint32_t least = value > 0 ? value : 1;
    return least < most ? least : most;
}

void relguard_begin(relguard *guard, const relguard_rule *rule, uint64_t now_ns) {
    memset(guard, 0, sizeof *guard);
    guard->rule = *rule;
    guard->rule.late_last = between(rule->late_last, RELGUARD_TIMES);
    guard->rule.slow_last = between(rule->slow_last, RELGUARD_TIMES);
    guard->rule.slow_least = between(rule->slow_least, guard->rule.slow_last);
    guard->rule.worse_total = between(rule->worse_total, UINT32_MAX);
    guard->rule.judged_total = between(rule->judged_total, UINT32_MAX);
    guard->heard_ns = now_ns;
}

static bool is_named_twice(const relguard_limit *limits, uint32_t count) {
    for (uint32_t right = 1; right < count; right++) {
        for (uint32_t left = 0; left < right; left++) {
            if (strncmp(limits[left].name, limits[right].name, RELGUARD_NAME) == 0) return true;
        }
    }
    return false;
}

static bool may_begin(const relguard_limit *limits, uint32_t count) {
    if (count > RELGUARD_NAMED || is_named_twice(limits, count)) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (limits[index].name[0] == 0) return false;
    }
    return true;
}

bool relguard_step(relguard *guard, const relguard_limit *limits, uint32_t count) {
    if (guard->answer.word == RELGUARD_STOP || !may_begin(limits, count)) return false;
    guard->figure_count = 0;
    guard->refused = false;
    for (uint32_t index = 0; index < count; index++) {
        relguard_figure *figure = relguard_enter(guard, limits[index].name);
        figure->factor = limits[index].factor;
        figure->least_total = between(limits[index].least_total, UINT32_MAX);
        figure->named = true;
    }
    return true;
}
