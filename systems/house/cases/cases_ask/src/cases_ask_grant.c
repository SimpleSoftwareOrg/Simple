#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { GRANT_KEYS = 4, REVOKE_KEYS = 2, LEVELS = 2 };

static const char *const grant_keys[GRANT_KEYS] = {"case", "person", "level", "until"};
static const char *const revoke_keys[REVOKE_KEYS] = {"case", "person"};
static const char *const level_words[LEVELS] = {"view", "contribute"};
static const cases_words_choice level_choice = {.name = "level", .words = level_words, .wrong = "level must be view or contribute",
                                              .count = LEVELS, .first = CASES_LEVEL_VIEW};

typedef struct grant_draft {
    cases_access_set event;
    const cases_keep_case *found;
} grant_draft;

static void read_grant(const cases_ask_run *run, grant_draft *draft) {
    cases_access_set *event = &draft->event;
    (void)cases_words_id(run->reader, "case", true, &event->case_id);
    (void)cases_words_id(run->reader, "person", true, &event->person);
    event->level = cases_words_pick(run->reader, &level_choice);
    if (event->level == 0u && !args_failing(run->reader)) args_fail(run->reader, "level is required: view or contribute");
    if (cases_words_day(run->reader, "until", &event->end_day) == ARGS_GIVEN && event->end_day < run->today) {
        args_fail(run->reader, "until must be today or later");
    }
    if (args_failing(run->reader) || house_roles_active(run->facts.roles, event->person)) return;
    cases_ask_fail_number(run->reader, "person ", event->person, " is not an active directory person");
}

static void fill_granted(rows *builder, const void *subject) {
    const grant_draft *draft = subject;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Granted ");
    cases_words_put_level(builder, draft->event.level);
    rows_literal(builder, " access to case ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, draft->event.case_id);
    rows_literal(builder, " for person ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, draft->event.person);
    if (draft->event.end_day != 0) {
        rows_literal(builder, " until ");
        cases_words_put_day(builder, draft->event.end_day);
    }
    rows_literal(builder, ". Every view is recorded in the case audit.\n");
}

static void grant_room(const cases_ask_run *run, const grant_draft *draft) {
    if (args_failing(run->reader) || cases_keep_grant_of(run->facts.book, draft->event.case_id, draft->event.person) != NULL) return;
    if (cases_keep_grant_count(run->facts.book) < CASES_KEEP_GRANTS) return;
    cases_ask_limit(run, "Refused: the case book holds 512 grants, the most it can; revoke one first; nothing was changed.");
}

void cases_ask_grant(const cases_ask_run *run) {
    grant_draft draft = {.event = {.editor = run->caller.person}};
    house_case_ask ask = {.action = HOUSE_CASE_GRANT};
    rows_reply reply = {.fill = fill_granted, .subject = &draft};
    cases_ask_known(run, grant_keys, GRANT_KEYS);
    read_grant(run, &draft);
    ask.grant = (house_grant){.person = draft.event.person, .end_day = draft.event.end_day, .level = draft.event.level,
                              .ends = draft.event.end_day != 0};
    draft.found = cases_ask_case(run, draft.event.case_id, &ask);
    grant_room(run, &draft);
    if (cases_ask_refused(run) || !cases_ask_emit_access_set(run->out, &draft.event)) return;
    run->seen->items = 1;
    cases_ask_reply(run, &reply);
}

static void revoked(const cases_ask_run *run, const cases_access_set *event) {
    cases_ask_note note = {.head = "Revoked the access of person ", .middle = " to case ", .tail = ".", .first = event->person,
                           .second = event->case_id};
    if (cases_keep_grant_of(run->facts.book, event->case_id, event->person) == NULL) {
        note.head = "Nothing to revoke: person ";
        note.middle = " has no access to case ";
        note.tail = "; nothing was changed.";
    } else if (!cases_ask_emit_access_set(run->out, event)) {
        return;
    }
    cases_ask_noted(run, &note);
}

void cases_ask_revoke(const cases_ask_run *run) {
    cases_access_set event = {.editor = run->caller.person, .level = CASES_LEVEL_REVOKED};
    house_case_ask ask = {.action = HOUSE_CASE_REVOKE};
    cases_ask_known(run, revoke_keys, REVOKE_KEYS);
    (void)cases_words_id(run->reader, "case", true, &event.case_id);
    (void)cases_words_id(run->reader, "person", true, &event.person);
    ask.grant.person = event.person;
    (void)cases_ask_case(run, event.case_id, &ask);
    if (cases_ask_refused(run)) return;
    revoked(run, &event);
}
