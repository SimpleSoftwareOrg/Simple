#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { SET_KEYS = 4, GET_KEYS = 1 };
enum { PART_ALIAS, PART_DESCRIPTION, PART_CONTACTS };

static const char *const set_keys[SET_KEYS] = {"profile", "alias", "description", "contacts"};
static const char *const get_keys[GET_KEYS] = {"profile"};

static const cases_words_text_rule alias_rule = {
    .name = "alias", .missing = "alias is required for a new profile",
    .wrong = "alias must be 1 to 64 bytes of text without control characters, such as guest-a", .least = 1,
    .most = CASES_ALIAS_MAX};
static const cases_words_text_rule description_rule = {
    .name = "description", .wrong = "description must be at most 3000 bytes of text; new line and tab are its only control characters",
    .most = CASES_PROFILE_DESCRIPTION_MAX, .long_text = true};
static const cases_words_text_rule contacts_rule = {
    .name = "contacts", .wrong = "contacts must be at most 1000 bytes of text; new line and tab are its only control characters",
    .most = CASES_CONTACTS_MAX, .long_text = true};

typedef struct person_draft {
    cases_person_set event;
    cases_file_person_texts texts;
    const cases_file_profile *found;
} person_draft;

static void read_texts(const cases_ask_run *run, person_draft *draft) {
    cases_words_text_rule alias = alias_rule;
    if (draft->found != NULL) alias.missing = NULL;
    draft->texts.alias = cases_words_text(run->reader, &alias);
    draft->texts.description = cases_words_text(run->reader, &description_rule);
    draft->texts.contacts = cases_words_text(run->reader, &contacts_rule);
}

static void keep_old(const cases_ask_run *run, person_draft *draft, const cases_file_person_texts *given) {
    cases_file_person_texts old = {0};
    if (draft->found == NULL || !cases_file_person_texts_of(run->facts.people, draft->found, &old)) return;
    if (given->alias.ptr == NULL) draft->texts.alias = old.alias;
    if (given->description.ptr == NULL) draft->texts.description = old.description;
    if (given->contacts.ptr == NULL) draft->texts.contacts = old.contacts;
}

static void name_profile(const cases_ask_run *run, person_draft *draft) {
    uint64_t salt = run->head->seq ^ (uint64_t)run->head->time_us ^ run->call->ticket.conn;
    if (draft->event.profile != 0u) {
        cases_ask_outcome(run, CASES_SEEN_NOT_FOUND);
        cases_ask_fail_number(run->reader, "Not found: there is no profile ", draft->event.profile, " that you may see.");
        return;
    }
    if (cases_file_bounded(run->facts.people->count, CASES_FILE_PROFILES) >= CASES_FILE_PROFILES) {
        cases_ask_limit(run, "Refused: the case files hold 512 profiles, the most they can; nothing was changed.");
        return;
    }
    draft->event.profile = cases_file_new_profile(run->facts.people, salt);
    if (draft->event.profile == 0u) cases_ask_limit(run, "Failed: no free profile number was found; nothing was changed.");
}

static void room_for(const cases_ask_run *run, person_draft *draft) {
    uint16_t alias_bytes = core_at_most_u16(draft->texts.alias.len, CASES_ALIAS_MAX);
    uint16_t description_bytes = core_at_most_u16(draft->texts.description.len, CASES_PROFILE_DESCRIPTION_MAX);
    uint16_t contacts_bytes = core_at_most_u16(draft->texts.contacts.len, CASES_CONTACTS_MAX);
    uint32_t need = (uint32_t)alias_bytes + description_bytes + contacts_bytes;
    if (args_failing(run->reader)) return;
    draft->event.alias_bytes = alias_bytes;
    draft->event.description_bytes = description_bytes;
    draft->event.contacts_bytes = contacts_bytes;
    if (cases_file_people_room(run->facts.people, draft->event.profile) >= need) return;
    cases_ask_limit(run, "Refused: the profile texts are full; write shorter texts; nothing was changed.");
}

static bool store_person(const cases_ask_run *run, const person_draft *draft) {
    cases_ask_record record = {.kind = CASES_PERSON_SET, .fixed = &draft->event};
    record.parts[PART_ALIAS] = draft->texts.alias;
    record.parts[PART_DESCRIPTION] = draft->texts.description;
    record.parts[PART_CONTACTS] = draft->texts.contacts;
    return !cases_ask_refused(run) && cases_ask_emit(run, &record);
}

void cases_ask_set_person(const cases_ask_run *run) {
    person_draft draft = {.event = {.editor = run->caller.person}};
    cases_file_person_texts given = {0};
    cases_ask_note note = {.head = "Saved profile ", .tail = ". Aliases only, never real names; it is kept indefinitely."};
    cases_ask_known(run, set_keys, SET_KEYS);
    draft.event.profile = cases_words_id(run->reader, "profile", false);
    cases_ask_profile(run, draft.event.profile, HOUSE_CASE_SET_PERSON, &draft.found);
    if (!args_failing(run->reader) && draft.found == NULL) name_profile(run, &draft);
    read_texts(run, &draft);
    given = draft.texts;
    keep_old(run, &draft, &given);
    room_for(run, &draft);
    if (!store_person(run, &draft)) return;
    run->seen->profile = draft.event.profile;
    note.first = draft.event.profile;
    cases_ask_noted(run, &note);
}

void cases_ask_person(const cases_ask_run *run) {
    uint32_t profile = 0;
    cases_file_viewer viewer = cases_ask_viewer(run);
    cases_file_show_person shown = {.viewer = &viewer, .actions = run->facts.actions};
    rows_reply reply = {.fill = cases_file_show_fill_person, .subject = &shown};
    cases_ask_known(run, get_keys, GET_KEYS);
    profile = cases_words_id(run->reader, "profile", true);
    cases_ask_profile(run, profile, HOUSE_CASE_PERSON, &shown.found);
    if (shown.found != NULL && !args_failing(run->reader) &&
        !cases_file_person_texts_of(run->facts.people, shown.found, &shown.texts)) {
        cases_ask_limit(run, "Failed: the texts of this profile were not kept; nothing was shown.");
    }
    if (cases_ask_refused(run)) return;
    run->seen->items = 1;
    cases_ask_reply(run, &reply);
}
