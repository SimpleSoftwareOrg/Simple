#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landdoor/landdoor.h"
#include "lib/ds/landdoor/src/landdoor_internal.h"

typedef landdoor_rc (*fact_rule)(landdoor *door, const landdoor_fact *fact);

static bool is_reason(landdoor_reason reason) {
    return (uint32_t)reason != LANDDOOR_NO_REASON && (uint32_t)reason < LANDDOOR_ROWS;
}

static bool needs_a_person(landdoor_reason reason) {
    return reason == LANDDOOR_STOPPED || reason == LANDDOOR_WRONG_TREE;
}

static landdoor_rc start(landdoor *door, const landdoor_fact *fact) {
    landdoor_rc answer = LANDDOOR_ALREADY_SO;
    for (uint32_t reason = LANDDOOR_OTHER_WRITER; reason < LANDDOOR_ROWS; reason++) {
        landdoor_row *row = &door->rows[reason];
        if (!landdoor_must_be_told(reason) || row->word == LANDDOOR_HOLDS) continue;
        if (row->word == LANDDOOR_NOT_TOLD && row->since_s == fact->time_s) continue;
        *row = (landdoor_row){LANDDOOR_NOT_TOLD, fact->time_s};
        answer = LANDDOOR_APPLIED;
    }
    return answer;
}

static landdoor_rc begin(landdoor *door, const landdoor_fact *fact) {
    landdoor_row *row = &door->rows[fact->reason];
    bool withdrawn = fact->reason == LANDDOOR_ANSWER_WITHDRAWN;
    bool held = row->word == LANDDOOR_HOLDS;
    if (withdrawn && landdoor_withdraw(door, fact) != LANDDOOR_APPLIED) return LANDDOOR_ALREADY_SO;
    if (held) return withdrawn ? LANDDOOR_APPLIED : LANDDOOR_ALREADY_SO;
    *row = (landdoor_row){LANDDOOR_HOLDS, fact->time_s};
    return LANDDOOR_APPLIED;
}

static landdoor_rc end(landdoor *door, landdoor_reason reason) {
    if (!landdoor_stands(door, reason)) return LANDDOOR_DOES_NOT_HOLD;
    door->rows[reason] = (landdoor_row){.word = LANDDOOR_OVER};
    return LANDDOOR_APPLIED;
}

static landdoor_rc end_by_machine(landdoor *door, const landdoor_fact *fact) {
    if (needs_a_person(fact->reason)) return LANDDOOR_ONLY_A_PERSON;
    if (fact->reason == LANDDOOR_ANSWER_WITHDRAWN) {
        landdoor_rc proven = landdoor_prove_again(door, fact);
        if (proven != LANDDOOR_APPLIED || door->count != 0 || door->unnamed != 0) return proven;
    }
    return end(door, fact->reason);
}

static landdoor_rc end_by_person(landdoor *door, const landdoor_fact *fact) {
    bool withdrawn = fact->reason == LANDDOOR_ANSWER_WITHDRAWN;
    if (!withdrawn && !needs_a_person(fact->reason)) return LANDDOOR_NOT_FOR_A_PERSON;
    if (withdrawn) {
        door->count = 0;
        door->unnamed = 0;
    }
    return end(door, fact->reason);
}

static const fact_rule rules[] = {
    [LANDDOOR_BEGAN] = begin,
    [LANDDOOR_GONE] = end_by_machine,
    [LANDDOOR_PERSON_OPENED] = end_by_person,
};

landdoor_rc landdoor_apply(landdoor *door, const landdoor_fact *fact) {
    uint32_t kind = (uint32_t)fact->kind;
    if (kind == LANDDOOR_STARTED) return start(door, fact);
    if (kind == LANDDOOR_NO_FACT || kind >= sizeof rules / sizeof rules[0]) return LANDDOOR_UNKNOWN_FACT;
    if (!is_reason(fact->reason)) return LANDDOOR_UNKNOWN_REASON;
    return rules[kind](door, fact);
}
