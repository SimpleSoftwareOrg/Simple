#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

cases_file_viewer cases_ask_viewer(const cases_ask_run *run) {
    return (cases_file_viewer){.caller = &run->caller, .book = run->facts.book, .people = run->facts.people,
                               .room = &run->scratch->links, .today = run->today};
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
    cases_file_viewer viewer = cases_ask_viewer(run);
    house_verdict verdict;
    *found = NULL;
    if (args_failing(run->reader)) return false;
    *found = cases_file_profile_of(run->facts.people, profile);
    verdict = cases_file_profile_verdict(&viewer, *found, action);
    run->seen->profile = profile;
    cases_ask_outcome(run, verdict.audit);
    if (verdict.answer == HOUSE_ALLOWED) return true;
    fail_profile(run, profile, verdict.answer);
    return false;
}

void cases_ask_kept_profile(const cases_ask_run *run, uint32_t profile) {
    if (args_failing(run->reader)) return;
    run->seen->profile = profile;
    if (cases_file_profile_kept(run->facts.people, profile)) return;
    cases_ask_outcome(run, CASES_SEEN_NOT_FOUND);
    cases_ask_fail_number(run->reader, "Not found: there is no profile ", profile, " that you may see.");
}
