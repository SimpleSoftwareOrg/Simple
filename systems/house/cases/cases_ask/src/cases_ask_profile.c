#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

static const house_profile_facts *profile_facts(const cases_ask_run *run, const cases_file_profile *found) {
    cases_ask_links *links = &run->scratch->links;
    const cases_people *people = run->facts.people;
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    memset(links, 0, sizeof *links);
    links->profile.links = links->pointers;
    links->profile.erased = found->erased != 0u;
    for (uint32_t index = 0; index < count && links->profile.link_count < CASES_ASK_PROFILE_CASES; index++) {
        uint32_t held = links->profile.link_count;
        if (people->links[index].profile != found->profile) continue;
        cases_keep_facts(run->facts.book, people->links[index].case_id, &links->facts[held]);
        links->pointers[held] = &links->facts[held];
        links->profile.link_count = held + 1u;
    }
    return &links->profile;
}

static house_verdict profile_verdict(const cases_ask_run *run, const cases_file_profile *found, uint8_t action) {
    house_case_ask ask = {.action = action, .today = run->today};
    if (found != NULL) ask.profile = profile_facts(run, found);
    return house_access_case(&run->caller, &ask);
}

static void fail_profile(const cases_ask_run *run, uint32_t profile, uint8_t answer) {
    if (answer == HOUSE_NOT_FOUND && profile != 0u) {
        cases_ask_fail_number(run->reader, "Not found: there is no profile ", profile, " that you may see.");
        return;
    }
    cases_ask_outcome(run, CASES_SEEN_REFUSED);
    args_fail(run->reader, "Refused: only owners can make or change profiles; nothing was changed.");
}

bool cases_ask_profile(const cases_ask_run *run, uint32_t profile, uint8_t action, const cases_file_profile **found) {
    house_verdict verdict;
    *found = NULL;
    if (args_failing(run->reader)) return false;
    *found = cases_file_profile_of(run->facts.people, profile);
    verdict = profile_verdict(run, *found, action);
    run->seen->profile = profile;
    cases_ask_outcome(run, verdict.audit);
    if (verdict.answer == HOUSE_ALLOWED) return true;
    fail_profile(run, profile, verdict.answer);
    return false;
}

bool cases_ask_may_see_profile(const cases_ask_run *run, const cases_file_profile *found) {
    return profile_verdict(run, found, HOUSE_CASE_PERSON).answer == HOUSE_ALLOWED;
}

bool cases_ask_may_see_id(const cases_ask_run *run, uint32_t case_id) {
    const cases_keep_case *found = cases_keep_find(run->facts.book, case_id);
    return found != NULL && cases_ask_may_see(run, found);
}

uint32_t cases_ask_profile_cases(const cases_ask_run *run, uint32_t profile) {
    const cases_people *people = run->facts.people;
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (people->links[index].profile == profile && cases_ask_may_see_id(run, people->links[index].case_id)) seen++;
    }
    return seen;
}

void cases_ask_kept_profile(const cases_ask_run *run, uint32_t profile) {
    if (args_failing(run->reader)) return;
    run->seen->profile = profile;
    if (cases_file_profile_kept(run->facts.people, profile)) return;
    cases_ask_outcome(run, CASES_SEEN_NOT_FOUND);
    cases_ask_fail_number(run->reader, "Not found: there is no profile ", profile, " that you may see.");
}
