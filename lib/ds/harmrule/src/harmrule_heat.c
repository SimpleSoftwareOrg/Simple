#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/harmrule/harmrule.h"

enum { PROCESSOR_LIMIT = 90, DISK_LIMIT = 70, BACK = 5, LENGTH_S = 300, GAP_S = 120 };

static harmrule_heat_rule usual_of(harmrule_cause cause, uint32_t limit) {
    return (harmrule_heat_rule){.cause = cause, .limit = limit, .back = BACK, .length_s = LENGTH_S, .gap_s = GAP_S};
}

harmrule_heat_rule harmrule_processor_usual(void) {
    return usual_of(HARMRULE_PROCESSOR_HEAT, PROCESSOR_LIMIT);
}

harmrule_heat_rule harmrule_disk_usual(void) {
    return usual_of(HARMRULE_DISK_HEAT, DISK_LIMIT);
}

static harmrule_side side_of(const harmrule_heat_rule *rule, int64_t degrees) {
    uint32_t cool_most = rule->limit > rule->back ? rule->limit - rule->back : 0;
    if (degrees < 0) return HARMRULE_NO_SIDE;
    if (degrees > rule->limit) return HARMRULE_HOT_SIDE;
    return degrees <= cool_most ? HARMRULE_COOL_SIDE : HARMRULE_BETWEEN;
}

static uint64_t step_of(const harmrule_heat_rule *rule, const harmrule_heat *heat, uint64_t at_s) {
    uint64_t passed_s = at_s > heat->at_s ? at_s - heat->at_s : 0;
    return heat->known && passed_s <= rule->gap_s ? passed_s : 0;
}

static void follow(const harmrule_heat_rule *rule, harmrule_heat *heat, harmrule_side side, uint64_t step_s) {
    if (side != heat->side) heat->run_s = 0;
    else if (heat->run_s < rule->length_s) heat->run_s += step_s;
    heat->side = side;
    if (heat->answer.verdict == HARMRULE_UNKNOWN) heat->answer.verdict = HARMRULE_FINE;
    if (heat->run_s < rule->length_s) return;
    if (side == HARMRULE_HOT_SIDE) heat->answer = (harmrule_answer){HARMRULE_HOT, rule->cause};
    if (side == HARMRULE_COOL_SIDE) heat->answer = (harmrule_answer){HARMRULE_FINE, HARMRULE_NO_CAUSE};
}

harmrule_answer harmrule_heat_look(const harmrule_heat_rule *rule, harmrule_heat *heat, const harmrule_heat_sample *sample) {
    harmrule_side side = side_of(rule, sample->degrees);
    if (side != HARMRULE_NO_SIDE) follow(rule, heat, side, step_of(rule, heat, sample->at_s));
    heat->known = side != HARMRULE_NO_SIDE;
    heat->at_s = sample->at_s;
    return heat->answer;
}
