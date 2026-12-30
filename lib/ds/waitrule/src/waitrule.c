#include "lib/ds/waitrule/waitrule.h"

#include <stdbool.h>
#include <stdint.h>

enum { WARM_HALVES = 2 };

waitrule_rule waitrule_usual(void) {
    static const waitrule_rule usual = {.margin_s = 30, .hold_most_s = 540, .usual_warm_s = 300, .rest_after_s = 1800, .stills_most = 3};
    return usual;
}

static uint32_t warm_of(const waitrule_rule *rule, uint32_t warm_s) {
    bool unknown = warm_s == 0 || warm_s / WARM_HALVES < rule->margin_s;
    return unknown ? rule->usual_warm_s : warm_s;
}

static uint32_t hold_of(const waitrule_rule *rule, uint32_t warm_s) {
    uint32_t safe_s = warm_s > rule->margin_s ? warm_s - rule->margin_s : 0;
    uint32_t hold_s = safe_s < rule->hold_most_s ? safe_s : rule->hold_most_s;
    return hold_s > 0 ? hold_s : 1;
}

waitrule_answer waitrule_ask(const waitrule_rule *rule, const waitrule_wait *wait) {
    uint32_t warm_s = warm_of(rule, wait->warm_s);
    uint32_t hold_s = hold_of(rule, warm_s);
    uint32_t left_s = wait->expected_s > wait->waited_s ? wait->expected_s - wait->waited_s : 0;
    bool tired = warm_s <= rule->usual_warm_s && wait->stills >= rule->stills_most;
    if (wait->can_go_on && left_s > rule->rest_after_s) return (waitrule_answer){.verdict = WAITRULE_REST};
    if (wait->held_s < hold_s) return (waitrule_answer){.verdict = WAITRULE_HOLD, .hold_s = hold_s - wait->held_s};
    return (waitrule_answer){.verdict = wait->can_go_on && tired ? WAITRULE_REST : WAITRULE_STILL};
}
