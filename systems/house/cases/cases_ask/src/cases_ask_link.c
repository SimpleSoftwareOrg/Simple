#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { ROLE_KEYS = 3, RELATE_KEYS = 3, ROLES = 6 };

static const char *const role_keys[ROLE_KEYS] = {"case", "profile", "role"};
static const char *const relate_keys[RELATE_KEYS] = {"case", "other", "related"};
static const char *const role_words[ROLES] = {"none", "subject", "victim", "witness", "reporter", "staff"};
static const cases_words_choice role_choice = {.name = "role", .words = role_words,
                                             .wrong = "role must be subject, victim, witness, reporter, staff or none",
                                             .count = ROLES, .first = 1};

static uint8_t read_role(const cases_ask_run *run) {
    uint8_t picked = cases_words_pick(run->reader, &role_choice);
    if (picked == 0u && !args_failing(run->reader)) args_fail(run->reader, "role is required: subject, victim, witness, reporter, staff or none");
    return picked > 0u ? (picked - 1u) & UINT8_MAX : 0u;
}

static void check_profile(const cases_ask_run *run, uint32_t profile) {
    const cases_file_profile *found = cases_file_profile_of(run->facts.people, profile);
    run->seen->profile = profile;
    if (args_failing(run->reader) || (found != NULL && found->erased == 0u)) return;
    cases_ask_outcome(run, CASES_SEEN_NOT_FOUND);
    cases_ask_fail_number(run->reader, "Not found: there is no profile ", profile, " that you may see.");
}

static void link_room(const cases_ask_run *run, const cases_person_role *event) {
    const cases_people *people = run->facts.people;
    if (args_failing(run->reader) || event->role == CASES_ROLE_NONE) return;
    if (cases_file_link_of(people, event->case_id, event->profile) != NULL) return;
    if (cases_file_bounded(people->link_count, CASES_FILE_LINKS) >= CASES_FILE_LINKS) {
        cases_ask_limit(run, "Refused: the case files hold 1024 profile roles, the most they can; nothing was changed.");
        return;
    }
    if (cases_file_profile_links(people, event->profile) < CASES_FILE_PROFILE_CASES) return;
    cases_ask_limit(run, "Refused: this profile is already part of 32 cases, the most; nothing was changed.");
}

static void say_role(const cases_ask_run *run, const cases_person_role *event, bool changed) {
    cases_ask_note note = {.head = "Profile ", .middle = " now has its role in case ", .tail = ".", .first = event->profile,
                           .second = event->case_id};
    if (event->role == CASES_ROLE_NONE) note.middle = " is no longer part of case ";
    if (!changed) note.middle = " was not part of case ";
    if (!changed) note.tail = "; nothing was changed.";
    cases_ask_noted(run, &note);
}

void cases_ask_role(const cases_ask_run *run) {
    cases_person_role event = {.editor = run->caller.person};
    house_case_ask ask = {.action = HOUSE_CASE_UPDATE};
    cases_ask_record record = {.kind = CASES_PERSON_ROLE, .fixed = &event};
    bool changed = true;
    cases_ask_known(run, role_keys, ROLE_KEYS);
    (void)cases_words_id(run->reader, "case", true, &event.case_id);
    (void)cases_words_id(run->reader, "profile", true, &event.profile);
    event.role = read_role(run);
    (void)cases_ask_case(run, event.case_id, &ask);
    check_profile(run, event.profile);
    link_room(run, &event);
    if (cases_ask_refused(run)) return;
    if (event.role == CASES_ROLE_NONE) changed = cases_file_link_of(run->facts.people, event.case_id, event.profile) != NULL;
    if (changed && !cases_ask_emit(run, &record)) return;
    run->seen->items = 1;
    say_role(run, &event, changed);
}

static void check_other(const cases_ask_run *run, const cases_related *event) {
    const cases_keep_case *other = cases_keep_find(run->facts.book, event->other);
    if (args_failing(run->reader)) return;
    if (event->other == event->case_id) {
        cases_ask_limit(run, "other must be another case");
    } else if (other == NULL || other->erased != 0u) {
        cases_ask_outcome(run, CASES_SEEN_NOT_FOUND);
        cases_ask_fail_number(run->reader, "Not found: there is no case ", event->other, " that you may see.");
    } else if (event->related != 0u && !cases_file_related(run->facts.people, event->case_id, event->other) &&
               cases_file_bounded(run->facts.people->pair_count, CASES_FILE_PAIRS) >= CASES_FILE_PAIRS) {
        cases_ask_limit(run, "Refused: the case files hold 256 links between cases, the most they can; nothing was changed.");
    }
}

void cases_ask_relate(const cases_ask_run *run) {
    cases_related event = {.editor = run->caller.person, .related = 1};
    house_case_ask ask = {.action = HOUSE_CASE_UPDATE};
    cases_ask_record record = {.kind = CASES_RELATED, .fixed = &event};
    cases_ask_note note = {.head = "Case ", .middle = " is now linked to case ", .tail = ".", .first = 0, .second = 0};
    bool related = true;
    cases_ask_known(run, relate_keys, RELATE_KEYS);
    (void)cases_words_id(run->reader, "case", true, &event.case_id);
    (void)cases_words_id(run->reader, "other", true, &event.other);
    (void)cases_words_flag(run->reader, "related", &related);
    event.related = related ? 1u : 0u;
    (void)cases_ask_case(run, event.case_id, &ask);
    check_other(run, &event);
    if (cases_ask_refused(run) || !cases_ask_emit(run, &record)) return;
    note.first = event.case_id;
    note.second = event.other;
    if (!related) note.middle = " is no longer linked to case ";
    run->seen->items = 1;
    cases_ask_noted(run, &note);
}
