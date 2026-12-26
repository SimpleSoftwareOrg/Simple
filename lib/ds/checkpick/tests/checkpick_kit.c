#include "lib/ds/checkpick/tests/checkpick_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/checkpick/checkpick.h"

static checkpick_answer g_answer;

checkpick_check checkpick_kit_check(uint64_t number, checkrule_state state, uint32_t expected_ms) {
    return (checkpick_check){
        .number = number, .state = state, .expected_ms = expected_ms, .share = CHECKPICK_KIT_ONE_IN_TEN, .chance = 1000};
}

const checkpick_answer *checkpick_kit_choose(const checkpick_check *checks, uint32_t count, uint32_t budget_ms, uint64_t random) {
    checkpick_question question = {.checks = checks, .random = random, .count = count, .budget_ms = budget_ms};
    g_answer.expected_ms = UINT64_MAX;
    g_answer.picked = UINT32_MAX;
    g_answer.left_out = UINT32_MAX;
    g_answer.over_budget = true;
    return checkpick_choose(&question, &g_answer) ? &g_answer : NULL;
}

bool checkpick_kit_says(const checkpick_answer *answer, uint32_t place, uint32_t row, checkpick_reason reason) {
    return answer->picks[place].row == row && answer->picks[place].reason == reason;
}

bool checkpick_kit_draws(const checkpick_check *check, uint64_t random) {
    const checkpick_answer *answer = checkpick_kit_choose(check, 1, 0, random);
    return answer != NULL && answer->picked == 1 && checkpick_kit_says(answer, 0, 0, CHECKPICK_DRAWN);
}
