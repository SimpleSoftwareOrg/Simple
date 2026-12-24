#include <stddef.h>

#include "lib/view/acttable/src/acttable_internal.h"

static acttable_answer refused(acttable_reason reason) {
    return (acttable_answer){.verdict = ACTTABLE_NO, .reason = reason};
}

static uint32_t person_is(const acttable_asker *asker, const acttable_facts *facts) {
    uint32_t standing = ACTTABLE_SIGNED_IN;
    if (asker->person == 0) return 0;
    if (facts->whose == asker->person) standing |= ACTTABLE_WHOSE;
    if (facts->team) standing |= ACTTABLE_TEAM;
    if (asker->owner) standing |= ACTTABLE_OWNER | ACTTABLE_TEAM;
    return standing;
}

static uint32_t asker_is(const acttable_asker *asker, const acttable_facts *facts) {
    bool known = asker->kind == ACTS_ASKER_PERSON || asker->kind == ACTS_ASKER_AGENT || asker->kind == ACTS_ASKER_MACHINE;
    if (!known) return 0;
    if (asker->token || asker->kind == ACTS_ASKER_AGENT) return ACTTABLE_AGENT;
    return asker->kind == ACTS_ASKER_MACHINE ? ACTTABLE_MACHINE : person_is(asker, facts);
}

static acttable_reason why_not(uint32_t who, uint32_t standing) {
    if (standing == 0) return ACTTABLE_UNKNOWN_ASKER;
    if ((standing & ACTTABLE_PROGRAMS) != 0) return ACTTABLE_NOT_FOR_PROGRAMS;
    if ((who & ACTTABLE_TEAM) != 0) return ACTTABLE_NOT_OF_THIS_TEAM;
    if ((who & ACTTABLE_WHOSE) != 0) return ACTTABLE_NOT_YOURS;
    return (who & ACTTABLE_OWNER) != 0 ? ACTTABLE_OWNERS_ONLY : ACTTABLE_NOT_FOR_PEOPLE;
}

static acttable_answer judged(uint32_t who, uint32_t act, const acttable_asker *asker, const acttable_facts *facts) {
    uint32_t standing = asker_is(asker, facts);
    if ((who & standing) == 0) return refused(why_not(who, standing));
    return (acttable_answer){.verdict = act == 0 ? ACTTABLE_YES : ACTTABLE_TOUCH_FIRST, .act = act};
}

static acttable_answer judged_by_reach(uint32_t who, const acttable_asker *asker, const acttable_facts *facts) {
    const acttable_rule *everybody = acttable_rule_of(ACTTABLE_VERSION_FOR_ALL, ACTS_NEW_VERSION);
    if (facts->reach == ACTTABLE_ALL_USERS) return judged(everybody->who, everybody->act, asker, facts);
    bool known = facts->reach == ACTTABLE_ONE_PERSON || facts->reach == ACTTABLE_A_SHARE;
    return known ? judged(who, 0, asker, facts) : refused(ACTTABLE_UNKNOWN_REACH);
}

acttable_answer acttable_may(const acttable_row *row, const acttable_asker *asker, const acttable_facts *facts) {
    if (row == NULL) return refused(ACTTABLE_NO_ROW);
    if (acttable_row_problem(row) != ACTTABLE_FINE) return refused(ACTTABLE_UNSOUND_ROW);
    if (row->level == ACTTABLE_BY_REACH) return judged_by_reach(row->who, asker, facts);
    return judged(row->who, row->act, asker, facts);
}

acttable_answer acttable_question_may(acttable_question question, uint32_t act, const acttable_asker *asker, const acttable_facts *facts) {
    const acttable_rule *rule = acttable_rule_of(question, act);
    if (rule == NULL) return refused(ACTTABLE_NO_ROW);
    if (question == ACTTABLE_LIVE_ONLY_FOR_YOU) return judged_by_reach(rule->who, asker, facts);
    return judged(rule->who, rule->act, asker, facts);
}
