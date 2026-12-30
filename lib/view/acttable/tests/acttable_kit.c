#include "lib/view/acttable/tests/acttable_kit.h"

enum { KIT_ANA = 21, KIT_BEN = 22, KIT_CLEO = 23, KIT_DORA = 24 };

static const acttable_row g_rows[ACTTABLE_KIT_ROWS] = {
    {.name = "to_more_people", .event = 40, .who = ACTTABLE_WHOSE | ACTTABLE_OWNER | ACTTABLE_TEAM, .level = ACTTABLE_BY_REACH,
     .question = ACTTABLE_LIVE_ONLY_FOR_YOU, .act = ACTS_NEW_VERSION, .kept = true},
    {.name = "to_everybody", .event = 41, .who = ACTTABLE_TEAM, .level = ACTTABLE_TOUCH,
     .question = ACTTABLE_VERSION_FOR_ALL, .act = ACTS_NEW_VERSION, .kept = true},
    {.name = "send_back", .event = 42, .who = ACTTABLE_WHOSE | ACTTABLE_OWNER | ACTTABLE_TEAM, .level = ACTTABLE_NORMAL,
     .question = ACTTABLE_LIVE_ONLY_FOR_YOU, .kept = true},
    {.name = "public_text", .event = 43, .who = ACTTABLE_OWNER, .level = ACTTABLE_NORMAL,
     .question = ACTTABLE_PUBLIC_TEXT, .kept = true},
    {.name = "look", .event = 44, .who = ACTTABLE_SIGNED_IN | ACTTABLE_AGENT, .level = ACTTABLE_NORMAL},
    {.name = "ask_for_everybody", .event = 45, .who = ACTTABLE_AGENT, .level = ACTTABLE_NORMAL, .kept = true},
    {.name = "standing_yes", .event = 46, .who = ACTTABLE_OWNER, .level = ACTTABLE_TOUCH, .act = ACTS_STANDING_YES, .kept = true},
    {.name = "new_passkey", .event = 47, .who = ACTTABLE_WHOSE, .level = ACTTABLE_TOUCH,
     .question = ACTTABLE_KEY_RIGHT_MACHINE, .act = ACTS_NEW_PASSKEY, .kept = true},
    {.name = "without_guard", .event = 48, .who = ACTTABLE_OWNER, .level = ACTTABLE_TOUCH,
     .question = ACTTABLE_FAULT_WITHOUT_GUARD, .act = ACTS_FAULT_WITHOUT_GUARD, .kept = true},
};

const acttable acttable_kit_table = {.rows = g_rows, .count = ACTTABLE_KIT_ROWS};

const acttable_kit_wanted acttable_kit_whose_or_owner = {
    {ACTTABLE_NO_REASON, ACTTABLE_NO_REASON, ACTTABLE_NOT_YOURS, ACTTABLE_NOT_YOURS, ACTTABLE_NO_REASON, ACTTABLE_NOT_FOR_PROGRAMS,
     ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS}};

const acttable_kit_wanted acttable_kit_whose_team_or_owner = {
    {ACTTABLE_NO_REASON, ACTTABLE_NO_REASON, ACTTABLE_NO_REASON, ACTTABLE_NOT_OF_THIS_TEAM, ACTTABLE_NO_REASON, ACTTABLE_NOT_FOR_PROGRAMS,
     ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS}};

const acttable_kit_wanted acttable_kit_team = {
    {ACTTABLE_NOT_OF_THIS_TEAM, ACTTABLE_NO_REASON, ACTTABLE_NO_REASON, ACTTABLE_NOT_OF_THIS_TEAM, ACTTABLE_NO_REASON,
     ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS}};

const acttable_kit_wanted acttable_kit_owner = {
    {ACTTABLE_OWNERS_ONLY, ACTTABLE_OWNERS_ONLY, ACTTABLE_OWNERS_ONLY, ACTTABLE_OWNERS_ONLY, ACTTABLE_NO_REASON,
     ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS}};

const acttable_kit_wanted acttable_kit_whose = {
    {ACTTABLE_NO_REASON, ACTTABLE_NO_REASON, ACTTABLE_NOT_YOURS, ACTTABLE_NOT_YOURS, ACTTABLE_NOT_YOURS, ACTTABLE_NOT_FOR_PROGRAMS,
     ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS, ACTTABLE_NOT_FOR_PROGRAMS}};

const acttable_row *acttable_kit_row(acttable_kit_place place) {
    return &g_rows[place];
}

acttable_asker acttable_kit_who(acttable_kit_asker asker) {
    static const acttable_asker askers[ACTTABLE_KIT_ASKERS] = {
        [ACTTABLE_KIT_WHOSE] = {.person = KIT_ANA, .kind = ACTS_ASKER_PERSON},
        [ACTTABLE_KIT_WHOSE_IN_TEAM] = {.person = KIT_ANA, .kind = ACTS_ASKER_PERSON},
        [ACTTABLE_KIT_MEMBER] = {.person = KIT_BEN, .kind = ACTS_ASKER_PERSON},
        [ACTTABLE_KIT_STRANGER] = {.person = KIT_DORA, .kind = ACTS_ASKER_PERSON},
        [ACTTABLE_KIT_OWNER] = {.person = KIT_CLEO, .kind = ACTS_ASKER_PERSON, .owner = true},
        [ACTTABLE_KIT_AGENT] = {.person = KIT_ANA, .kind = ACTS_ASKER_AGENT, .owner = true},
        [ACTTABLE_KIT_MACHINE] = {.person = KIT_ANA, .kind = ACTS_ASKER_MACHINE, .owner = true},
        [ACTTABLE_KIT_WHOSE_TOKEN] = {.person = KIT_ANA, .kind = ACTS_ASKER_PERSON, .token = true},
        [ACTTABLE_KIT_OWNER_TOKEN] = {.person = KIT_CLEO, .kind = ACTS_ASKER_PERSON, .token = true, .owner = true},
    };
    return askers[asker];
}

acttable_facts acttable_kit_facts(acttable_kit_asker asker, acttable_reach reach) {
    bool outside = asker == ACTTABLE_KIT_WHOSE || asker == ACTTABLE_KIT_STRANGER || asker == ACTTABLE_KIT_OWNER;
    return (acttable_facts){.whose = KIT_ANA, .reach = reach, .team = !outside};
}

acttable_answer acttable_kit_may(const acttable_row *row, acttable_kit_asker asker, acttable_reach reach) {
    acttable_asker who = acttable_kit_who(asker);
    acttable_facts facts = acttable_kit_facts(asker, reach);
    return acttable_may(row, &who, &facts);
}

acttable_answer acttable_kit_question(const acttable_rule *rule, acttable_kit_asker asker, acttable_reach reach) {
    acttable_asker who = acttable_kit_who(asker);
    acttable_facts facts = acttable_kit_facts(asker, reach);
    return acttable_question_may(rule->question, rule->act, &who, &facts);
}

bool acttable_kit_is(acttable_answer answer, acttable_reason reason, uint32_t act) {
    if (reason != ACTTABLE_NO_REASON) return answer.verdict == ACTTABLE_NO && answer.reason == reason && answer.act == 0;
    return answer.verdict == (act == 0 ? ACTTABLE_YES : ACTTABLE_TOUCH_FIRST) && answer.reason == ACTTABLE_NO_REASON && answer.act == act;
}
