#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { SET_KEYS = 4, GET_KEYS = 1 };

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
    (void)cases_words_text(run->reader, &alias, &draft->texts.alias);
    (void)cases_words_text(run->reader, &description_rule, &draft->texts.description);
    (void)cases_words_text(run->reader, &contacts_rule, &draft->texts.contacts);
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
    uint32_t need = (draft->texts.alias.len + draft->texts.description.len + draft->texts.contacts.len) & UINT32_MAX;
    if (args_failing(run->reader)) return;
    draft->event.alias_bytes = draft->texts.alias.len & UINT16_MAX;
    draft->event.description_bytes = draft->texts.description.len & UINT16_MAX;
    draft->event.contacts_bytes = draft->texts.contacts.len & UINT16_MAX;
    if (cases_file_people_room(run->facts.people, draft->event.profile) >= need) return;
    cases_ask_limit(run, "Refused: the profile texts are full; write shorter texts; nothing was changed.");
}

void cases_ask_set_person(const cases_ask_run *run) {
    person_draft draft = {.event = {.editor = run->caller.person}};
    cases_file_person_texts given = {0};
    cases_ask_record record = {.kind = CASES_PERSON_SET, .fixed = &draft.event};
    cases_ask_note note = {.head = "Saved profile ", .tail = ". Aliases only, never real names; it is kept indefinitely."};
    cases_ask_known(run, set_keys, SET_KEYS);
    (void)cases_words_id(run->reader, "profile", false, &draft.event.profile);
    if (cases_ask_profile(run, draft.event.profile, HOUSE_CASE_SET_PERSON, &draft.found) && draft.found == NULL) name_profile(run, &draft);
    read_texts(run, &draft);
    given = draft.texts;
    keep_old(run, &draft, &given);
    room_for(run, &draft);
    record.parts[0] = draft.texts.alias;
    record.parts[1] = draft.texts.description;
    record.parts[2] = draft.texts.contacts;
    if (cases_ask_refused(run) || !cases_ask_emit(run, &record)) return;
    run->seen->profile = draft.event.profile;
    note.first = draft.event.profile;
    cases_ask_noted(run, &note);
}

typedef struct person_shown {
    const cases_ask_run *run;
    const cases_file_profile *found;
    cases_file_person_texts texts;
} person_shown;

static void put_case_line(rows *builder, const person_shown *shown, const cases_file_link *link) {
    const cases_file_outcome *outcome = cases_file_outcome_of(shown->run->facts.actions, link->case_id, link->profile);
    rows_literal(builder, "\n- case ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, link->case_id);
    rows_literal(builder, ": ");
    cases_file_show_put_role(builder, link->role);
    if (outcome == NULL) return;
    rows_literal(builder, "; outcome: ");
    cases_file_show_put_outcome(builder, outcome);
}

static void put_cases(rows *builder, const person_shown *shown) {
    const cases_people *people = shown->run->facts.people;
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    bool listed = false;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Cases:");
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_link *link = &people->links[index];
        if (link->profile != shown->found->profile || !cases_ask_may_see_id(shown->run, link->case_id)) continue;
        listed = true;
        put_case_line(builder, shown, link);
    }
    rows_literal(builder, listed ? "\n" : " none\n");
}

static void fill_person(rows *builder, const void *subject) {
    const person_shown *shown = subject;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Profile ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, shown->found->profile);
    rows_literal(builder, ": ");
    cases_words_put_plain(builder, shown->texts.alias);
    rows_literal(builder, "\n");
    if (shown->texts.description.len > 0u) rows_text(builder, CASES_ASK_KEY_TEXT, shown->texts.description);
    if (shown->texts.description.len > 0u) rows_literal(builder, "\n");
    if (shown->run->caller.role == HOUSE_ROLE_OWNER && shown->texts.contacts.len > 0u) {
        rows_literal(builder, "Contacts: ");
        rows_text(builder, CASES_ASK_KEY_TEXT, shown->texts.contacts);
        rows_literal(builder, "\n");
    }
    put_cases(builder, shown);
}

void cases_ask_person(const cases_ask_run *run) {
    uint32_t profile = 0;
    person_shown shown = {.run = run};
    rows_reply reply = {.fill = fill_person, .subject = &shown};
    cases_ask_known(run, get_keys, GET_KEYS);
    (void)cases_words_id(run->reader, "profile", true, &profile);
    (void)cases_ask_profile(run, profile, HOUSE_CASE_PERSON, &shown.found);
    if (shown.found != NULL && !args_failing(run->reader) &&
        !cases_file_person_texts_of(run->facts.people, shown.found, &shown.texts)) {
        cases_ask_limit(run, "Failed: the texts of this profile were not kept; nothing was shown.");
    }
    if (cases_ask_refused(run)) return;
    run->seen->items = 1;
    cases_ask_reply(run, &reply);
}
