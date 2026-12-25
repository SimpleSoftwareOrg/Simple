#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { ROLE_KEYS = 3, RELATE_KEYS = 3, ROLES = 6, DAY_ROOM = 16 };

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

static void link_room(const cases_ask_run *run, const cases_person_role *event) {
    const cases_people *people = run->facts.people;
    if (cases_file_link_of(people, event->case_id, event->profile) != NULL) return;
    if (cases_file_bounded(people->link_count, CASES_FILE_LINKS) >= CASES_FILE_LINKS) {
        cases_ask_limit(run, "Refused: the case files hold 1024 profile roles, the most they can; nothing was changed.");
        return;
    }
    if (cases_file_profile_links(people, event->profile) < CASES_FILE_PROFILE_CASES) return;
    cases_ask_limit(run, "Refused: this profile is already part of 32 cases, the most; nothing was changed.");
}

static void keep_banned(const cases_ask_run *run, const cases_person_role *event) {
    const cases_file_outcome *found = cases_file_outcome_of(run->facts.actions, event->case_id, event->profile);
    char day[DAY_ROOM] = {0};
    if (found == NULL) return;
    if (cases_file_link_of(run->facts.people, event->case_id, event->profile) == NULL) return;
    if (!cases_file_ban_holds(found) || found->ban_to < run->tonight) return;
    cases_ask_outcome(run, CASES_SEEN_INVALID);
    cases_ask_fail_number(run->reader, "Refused: profile ", event->profile, " has a ban until the night of ");
    core_buf_put_str(run->reader->text, (core_str_t){day, eutime_day_to_text(found->ban_to, day, sizeof day)});
    core_buf_put_str(run->reader->text, core_str_from_cstr("; withdraw it first; nothing was changed."));
}

static void check_role(const cases_ask_run *run, const cases_person_role *event) {
    if (args_failing(run->reader)) return;
    if (event->role == CASES_ROLE_NONE) keep_banned(run, event);
    if (event->role != CASES_ROLE_NONE) link_room(run, event);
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
    run->seen->profile = event.profile;
    cases_ask_kept_profile(run, event.profile);
    check_role(run, &event);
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
