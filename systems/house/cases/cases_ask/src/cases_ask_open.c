#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { OPEN_KEYS = 7, PLACES = 2, STATUSES = 4, REASONS = 2 };

static const char *const open_keys[OPEN_KEYS] = {"title", "description", "place", "night", "status", "assignee", "reason"};
static const char *const place_words[PLACES] = {"inside", "outside"};
static const char *const status_words[STATUSES] = {"open", "investigating", "decided", "closed"};
static const char *const reason_words[REASONS] = {"legal evidence", "stated"};
static const cases_words_choice place_choice = {.name = "place", .words = place_words, .wrong = "place must be inside or outside",
                                              .count = PLACES, .first = CASES_PLACE_INSIDE};
static const cases_words_choice status_choice = {.name = "status", .words = status_words,
                                               .wrong = "status must be open, investigating, decided or closed", .count = STATUSES,
                                               .first = CASES_STATUS_OPEN};
static const cases_words_choice reason_choice = {.name = "reason", .words = reason_words,
                                               .wrong = "reason must be legal evidence or stated", .count = REASONS,
                                               .first = CASES_REASON_LEGAL_EVIDENCE};
static const args_field title_field = {.name = "title", .missing = "title is required", .wrong = "title must be a string"};
static const args_field description_field = {.name = "description", .wrong = "description must be a string"};

typedef struct open_draft {
    cases_case_set event;
    core_str_t title;
    core_str_t description;
} open_draft;

static void read_texts(const cases_ask_run *run, open_draft *draft) {
    if (args_string(run->reader, &title_field, &draft->title) == ARGS_GIVEN) {
        if (draft->title.len < CASES_TITLE_MIN || draft->title.len > CASES_TITLE_MAX || !cases_words_text_holds(draft->title, false)) {
            args_fail(run->reader, "title must be 1 to 160 bytes of text without control characters");
        }
    }
    if (args_string(run->reader, &description_field, &draft->description) != ARGS_GIVEN) return;
    if (draft->description.len > CASES_DESCRIPTION_MAX || !cases_words_text_holds(draft->description, true)) {
        args_fail(run->reader, "description must be at most 16000 bytes of text; new line and tab are its only control characters");
    }
}

static void read_kinds(const cases_ask_run *run, open_draft *draft) {
    draft->event.place = cases_words_pick(run->reader, &place_choice);
    if (draft->event.place == 0u && !args_failing(run->reader)) args_fail(run->reader, "place is required: inside or outside");
    draft->event.status = cases_words_pick(run->reader, &status_choice);
    if (draft->event.status == 0u) draft->event.status = CASES_STATUS_OPEN;
    draft->event.reason = cases_words_pick(run->reader, &reason_choice);
    if (draft->event.reason == 0u) draft->event.reason = CASES_REASON_LEGAL_EVIDENCE;
}

static void read_people(const cases_ask_run *run, open_draft *draft) {
    uint32_t assignee = 0;
    if (cases_words_day(run->reader, "night", &draft->event.night) == ARGS_GIVEN && draft->event.night > run->today) {
        args_fail(run->reader, "night must be today or earlier");
    }
    assignee = cases_words_id(run->reader, "assignee", false);
    if (assignee == 0u) return;
    if (!house_roles_active(run->facts.roles, assignee)) {
        cases_ask_fail_number(run->reader, "assignee ", assignee, " is not an active directory person");
        return;
    }
    draft->event.assignee = assignee;
}

static void number_case(const cases_ask_run *run, open_draft *draft) {
    uint64_t salt = run->head->seq ^ (uint64_t)run->head->time_us ^ run->call->ticket.conn;
    if (cases_keep_count(run->facts.book) >= CASES_KEEP_CASES) {
        cases_ask_limit(run, "Refused: the case book holds 1024 cases, the most it can; nothing was changed.");
        return;
    }
    draft->event.number = cases_keep_next_number(run->facts.book, cases_words_year(run->today));
    if (draft->event.number == 0u) cases_ask_limit(run, "Refused: the 999 case numbers of this year are used up; nothing was changed.");
    draft->event.case_id = cases_keep_new_id(run->facts.book, salt);
    if (draft->event.case_id == 0u) cases_ask_limit(run, "Failed: no free case number was found; nothing was changed.");
}

static void room_for(const cases_ask_run *run, const open_draft *draft) {
    uint32_t need = core_at_most_u32(draft->title.len, CASES_TITLE_MAX) + core_at_most_u32(draft->description.len, CASES_DESCRIPTION_MAX);
    if (args_failing(run->reader) || cases_keep_room(run->facts.text, draft->event.case_id) >= need) return;
    cases_ask_limit(run, "Refused: the case texts are full; write a shorter description; nothing was changed.");
}

static bool send_case(const cases_ask_run *run, const open_draft *draft) {
    uint32_t bytes = core_at_most_u32(draft->title.len, CASES_TITLE_MAX) + core_at_most_u32(draft->description.len, CASES_DESCRIPTION_MAX);
    unsigned char *tail = cases_ask_emit_case_set(run->out, &draft->event, bytes);
    if (tail == NULL) return false;
    memcpy(tail, draft->title.ptr, draft->title.len);
    if (draft->description.len > 0u) memcpy(tail + draft->title.len, draft->description.ptr, draft->description.len);
    ev_commit(run->out);
    return true;
}

static void fill_opened(rows *builder, const void *subject) {
    const open_draft *draft = subject;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Opened case ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, draft->event.case_id);
    rows_literal(builder, " (");
    cases_words_put_number(builder, draft->event.number);
    rows_literal(builder, "): ");
    cases_words_put_plain(builder, draft->title);
    rows_literal(builder, ". It is kept indefinitely; every view and change is recorded in the case audit. "
                          "Use aliases in titles and descriptions, never real names.\n");
}

void cases_ask_open_case(const cases_ask_run *run) {
    open_draft draft = {.event = {.editor = run->caller.person}};
    rows_reply reply = {.fill = fill_opened, .subject = &draft};
    cases_ask_known(run, open_keys, OPEN_KEYS);
    read_texts(run, &draft);
    read_kinds(run, &draft);
    read_people(run, &draft);
    if (cases_ask_allowed(run, HOUSE_CASE_CREATE)) number_case(run, &draft);
    room_for(run, &draft);
    draft.event.title_bytes = core_at_most_u16(draft.title.len, CASES_TITLE_MAX);
    draft.event.description_bytes = core_at_most_u16(draft.description.len, CASES_DESCRIPTION_MAX);
    if (cases_ask_refused(run) || !send_case(run, &draft)) return;
    run->seen->case_id = draft.event.case_id;
    cases_ask_reply(run, &reply);
}
