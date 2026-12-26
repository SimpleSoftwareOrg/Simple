#include "lib/ds/checkrule/tests/checkrule_kit.h"

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/checkrule/checkrule.h"

enum { ENOUGH_RUNS = 300, ENOUGH_CHANCE = 10000, ENOUGH_WAIT_MS = 1000 };

void checkrule_kit_runs(checkrule_kit_case *given, uint32_t asked, uint32_t runs) {
    given->figures.asked_runs = asked;
    given->figures.runs = runs;
    given->figures.wait_timed = runs;
    given->figures.wait_ms = (uint64_t)runs * ENOUGH_WAIT_MS;
}

checkrule_kit_case checkrule_kit_good(void) {
    checkrule_kit_case given = {.limits = checkrule_usual()};
    given.figures.first_day = CHECKRULE_KIT_BEGAN;
    given.figures.chance = ENOUGH_CHANCE;
    given.facts.state = CHECKRULE_ALWAYS;
    given.facts.group = CHECKRULE_NO_GROUP;
    given.facts.stage = CHECKRULE_SWITCH;
    given.facts.today = CHECKRULE_KIT_TODAY;
    checkrule_kit_runs(&given, ENOUGH_RUNS - 1, ENOUGH_RUNS);
    return given;
}

checkrule_answer checkrule_kit_ask(const checkrule_kit_case *given) {
    return checkrule_next(&given->figures, &given->facts, &given->limits);
}

bool checkrule_kit_moves(const checkrule_kit_case *given, checkrule_state state, checkrule_reason reason) {
    checkrule_answer answer = checkrule_kit_ask(given);
    return answer.moves && answer.state == state && answer.reason == reason;
}

bool checkrule_kit_stays(const checkrule_kit_case *given, checkrule_reason reason) {
    checkrule_answer answer = checkrule_kit_ask(given);
    return !answer.moves && answer.state == given->facts.state && answer.reason == reason;
}
