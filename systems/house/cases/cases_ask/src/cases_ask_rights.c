#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

static const char owners_text[] = "Refused: only owners can grant or revoke access to a case; nothing was changed.";

bool cases_ask_admitted(const house_caller *caller) {
    if (caller->caller_class != HOUSE_CALLER_PERSON || caller->person == 0u || !caller->active) return false;
    return caller->role == HOUSE_ROLE_STAFF || caller->role == HOUSE_ROLE_OWNER;
}

static const uint8_t tool_actions[CASES_TOOLS] = {
    [CASES_TOOL_OPEN] = HOUSE_CASE_CREATE,          [CASES_TOOL_GET] = HOUSE_CASE_GET,
    [CASES_TOOL_LIST] = HOUSE_CASE_LIST,            [CASES_TOOL_GRANT] = HOUSE_CASE_GRANT,
    [CASES_TOOL_REVOKE] = HOUSE_CASE_REVOKE,        [CASES_TOOL_STATUS] = HOUSE_CASE_LIST,
    [CASES_TOOL_SET_PERSON] = HOUSE_CASE_SET_PERSON, [CASES_TOOL_PERSON] = HOUSE_CASE_PERSON,
    [CASES_TOOL_PEOPLE] = HOUSE_CASE_PEOPLE,        [CASES_TOOL_ROLE] = HOUSE_CASE_UPDATE,
    [CASES_TOOL_RELATE] = HOUSE_CASE_UPDATE,        [CASES_TOOL_ENTRY] = HOUSE_CASE_ADD_ENTRY,
    [CASES_TOOL_ENTRIES] = HOUSE_CASE_GET,          [CASES_TOOL_ACTION] = HOUSE_CASE_ADD_ACTION,
    [CASES_TOOL_DONE] = HOUSE_CASE_COMPLETE_ACTION, [CASES_TOOL_OUTCOME] = HOUSE_CASE_SET_OUTCOME,
    [CASES_TOOL_BANS] = HOUSE_CASE_BANS,            [CASES_TOOL_AUDIT] = HOUSE_CASE_AUDIT,
    [CASES_TOOL_ERASE] = HOUSE_CASE_ERASE,
};

uint8_t cases_ask_action_of(uint16_t tool) {
    return tool < CASES_TOOLS ? tool_actions[tool] : HOUSE_CASE_GET;
}

void cases_ask_fill_facts(const cases_ask_run *run, uint32_t case_id, house_case_facts *facts) {
    const cases_book *book = run->facts.book;
    const cases_keep_case *found = cases_keep_find(book, case_id);
    uint32_t count = cases_keep_grant_count(book);
    memset(facts, 0, sizeof *facts);
    facts->case_id = case_id;
    facts->erased = found == NULL || found->erased != 0u;
    for (uint32_t index = 0; index < count && facts->grant_count < HOUSE_GRANTS_MAX; index++) {
        const cases_keep_grant *grant = &book->grants[index];
        if (grant->case_id != case_id) continue;
        facts->grants[facts->grant_count] = (house_grant){.person = grant->person, .end_day = grant->end_day, .level = grant->level,
                                                          .ends = grant->end_day != 0};
        facts->grant_count++;
    }
}

const house_case_facts *cases_ask_facts_of(const cases_ask_run *run, const cases_keep_case *found) {
    cases_ask_fill_facts(run, found->case_id, &run->scratch->facts);
    return &run->scratch->facts;
}

static house_verdict verdict_of(const cases_ask_run *run, const cases_keep_case *found, const house_case_ask *ask) {
    house_case_ask asked = *ask;
    asked.target = found == NULL ? NULL : cases_ask_facts_of(run, found);
    asked.today = run->today;
    return house_access_case(&run->caller, &asked);
}

static void fail_answer(const cases_ask_run *run, uint32_t case_id, uint8_t answer, uint8_t action) {
    if (answer == HOUSE_NOT_FOUND) {
        cases_ask_fail_number(run->reader, "Not found: there is no case ", case_id, " that you may see.");
        return;
    }
    if (answer == HOUSE_FULL) {
        cases_ask_fail_number(run->reader, "Refused: case ", case_id,
                              " already grants access to 16 people, the most; revoke one first; nothing was changed.");
        return;
    }
    if (action == HOUSE_CASE_GRANT || action == HOUSE_CASE_REVOKE) {
        args_fail(run->reader, owners_text);
        return;
    }
    cases_ask_fail_number(run->reader, "Refused: you may not do this with case ", case_id, "; nothing was changed.");
}

const cases_keep_case *cases_ask_case(const cases_ask_run *run, uint32_t case_id, const house_case_ask *ask) {
    const cases_keep_case *found = NULL;
    house_verdict verdict;
    if (args_failing(run->reader)) return NULL;
    found = cases_keep_find(run->facts.book, case_id);
    verdict = verdict_of(run, found, ask);
    run->seen->case_id = case_id;
    cases_ask_outcome(run, verdict.audit);
    if (verdict.answer == HOUSE_ALLOWED) return found;
    fail_answer(run, case_id, verdict.answer, ask->action);
    return NULL;
}

bool cases_ask_may_see(const cases_ask_run *run, const cases_keep_case *found) {
    house_case_ask ask = {.action = HOUSE_CASE_GET};
    return verdict_of(run, found, &ask).answer == HOUSE_ALLOWED;
}

bool cases_ask_allowed(const cases_ask_run *run, uint8_t action) {
    house_case_ask ask = {.action = action};
    house_verdict verdict;
    if (args_failing(run->reader)) return false;
    verdict = verdict_of(run, NULL, &ask);
    cases_ask_outcome(run, verdict.audit);
    if (verdict.answer == HOUSE_ALLOWED) return true;
    if (action == HOUSE_CASE_CREATE) args_fail(run->reader, "Refused: only owners can open a case; nothing was changed.");
    args_fail(run->reader, "Refused: you may not do this; nothing was shown or changed.");
    return false;
}

void cases_ask_limit(const cases_ask_run *run, const char *text) {
    if (args_failing(run->reader)) return;
    cases_ask_outcome(run, CASES_SEEN_INVALID);
    args_fail(run->reader, text);
}
