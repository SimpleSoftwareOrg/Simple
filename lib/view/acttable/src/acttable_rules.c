#include <stddef.h>

#include "lib/view/acttable/acttable.h"

static const acttable_level g_levels[] = {
    [ACTS_NEW_VERSION] = ACTTABLE_TOUCH, [ACTS_KEY] = ACTTABLE_TOUCH,          [ACTS_MACHINE_IN] = ACTTABLE_TOUCH,
    [ACTS_MACHINE_OUT] = ACTTABLE_TOUCH, [ACTS_NEW_OWNER] = ACTTABLE_TOUCH,    [ACTS_NEW_PASSKEY] = ACTTABLE_TOUCH,
    [ACTS_DELETE] = ACTTABLE_TOUCH,      [ACTS_STANDING_YES] = ACTTABLE_TOUCH, [ACTS_MONEY_LIMIT] = ACTTABLE_TOUCH,
    [ACTS_PAPER_OPENER] = ACTTABLE_TOUCH, [ACTS_INTO_TEAM] = ACTTABLE_TOUCH,   [ACTS_FAULT_WITHOUT_GUARD] = ACTTABLE_TOUCH,
};

static const acttable_rule g_rules[ACTTABLE_RULES] = {
    {.question = ACTTABLE_MONEY, .act = ACTS_MONEY_LIMIT, .who = ACTTABLE_WHOSE | ACTTABLE_OWNER},
    {.question = ACTTABLE_VERSION_FOR_ALL, .act = ACTS_NEW_VERSION, .who = ACTTABLE_TEAM},
    {.question = ACTTABLE_LIVE_ONLY_FOR_YOU, .who = ACTTABLE_WHOSE | ACTTABLE_OWNER | ACTTABLE_TEAM},
    {.question = ACTTABLE_DELETE_FOR_GOOD, .act = ACTS_DELETE, .who = ACTTABLE_OWNER},
    {.question = ACTTABLE_KEY_RIGHT_MACHINE, .act = ACTS_KEY, .who = ACTTABLE_OWNER},
    {.question = ACTTABLE_KEY_RIGHT_MACHINE, .act = ACTS_MACHINE_IN, .who = ACTTABLE_OWNER},
    {.question = ACTTABLE_KEY_RIGHT_MACHINE, .act = ACTS_MACHINE_OUT, .who = ACTTABLE_OWNER},
    {.question = ACTTABLE_KEY_RIGHT_MACHINE, .act = ACTS_NEW_OWNER, .who = ACTTABLE_OWNER},
    {.question = ACTTABLE_KEY_RIGHT_MACHINE, .act = ACTS_NEW_PASSKEY, .who = ACTTABLE_WHOSE},
    {.question = ACTTABLE_KEY_RIGHT_MACHINE, .act = ACTS_PAPER_OPENER, .who = ACTTABLE_OWNER},
    {.question = ACTTABLE_KEY_RIGHT_MACHINE, .act = ACTS_INTO_TEAM, .who = ACTTABLE_OWNER},
    {.question = ACTTABLE_PUBLIC_TEXT, .who = ACTTABLE_OWNER},
    {.question = ACTTABLE_FAULT_WITHOUT_GUARD, .act = ACTS_FAULT_WITHOUT_GUARD, .who = ACTTABLE_OWNER},
};

acttable_level acttable_level_of(uint32_t act) {
    return act < sizeof g_levels / sizeof g_levels[0] ? g_levels[act] : ACTTABLE_NO_LEVEL;
}

const acttable_rule *acttable_rule_at(uint32_t index) {
    return index < ACTTABLE_RULES ? &g_rules[index] : NULL;
}

const acttable_rule *acttable_rule_of(acttable_question question, uint32_t act) {
    for (uint32_t index = 0; index < ACTTABLE_RULES; index++) {
        if (g_rules[index].question == question && g_rules[index].act == act) return &g_rules[index];
    }
    return NULL;
}

bool acttable_standing_may(acttable_question question, acttable_why why) {
    return question == ACTTABLE_VERSION_FOR_ALL && why == ACTTABLE_PLAN_ASKS;
}
