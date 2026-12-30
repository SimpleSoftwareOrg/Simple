#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/house/cases/cases_audit/cases_audit_show.h"

static const args_field offset_field = {.name = "offset", .wrong = "offset must be a number from 0 to 8192",
                                        .bad = "offset must be a number from 0 to 8192", .low = 0,
                                        .high = CASES_AUDIT_ALLOWED_ROWS};

enum { SHOWN = 2, ACTIONS = HOUSE_CASE_MEDIA_ORIGINAL + 1, OUTCOMES = CASES_SEEN_INVALID + 1,
       REASONS = CASES_WHY_FAILED + 1 };

static const char *const show_words[SHOWN] = {"allowed", "refused"};
static const cases_words_choice show_choice = {.name = "show", .words = show_words, .wrong = "show must be allowed or refused",
                                             .count = SHOWN, .first = 1};
static const char *const action_words[ACTIONS] = {
    "unknown", "list", "search", "get", "open", "update", "add entry", "add action", "complete action", "set outcome", "bans",
    "export", "people", "person", "set person", "grant", "revoke", "audit", "erase", "media get", "media attach", "save original"};
static const char *const outcome_words[OUTCOMES] = {"unknown", "allowed", "refused", "not found", "invalid"};
static const char *const why_words[REASONS] = {
    NULL, NULL, "no such file", "no access", "erased", "no active person has the email", "more than one person has the email",
    "no free place", "the request or the file does not fit", "the file was not stored"};

static void put_target(rows *builder, const cases_audit_row *row) {
    if (row->case_id != 0u) {
        rows_literal(builder, " | case ");
        rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, row->case_id);
    }
    if (row->profile != 0u) {
        rows_literal(builder, " | profile ");
        rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, row->profile);
    }
    if (row->media != 0u) {
        rows_literal(builder, " | file ");
        rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, row->media);
    }
}

static void put_outcome(rows *builder, const cases_audit_row *row) {
    const char *why = row->why < REASONS ? why_words[row->why] : NULL;
    rows_literal(builder, " | ");
    rows_literal(builder, outcome_words[row->outcome < OUTCOMES ? row->outcome : 0u]);
    if (why != NULL) {
        rows_literal(builder, ": ");
        rows_literal(builder, why);
    }
    rows_literal(builder, "\n");
}

static void put_rest(rows *builder, const cases_audit_row *row) {
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, row->calls);
    rows_literal(builder, " more refused calls since ");
    cases_words_put_time(builder, row->first_us);
    rows_literal(builder, "\n");
}

static void put_row(rows *builder, const cases_audit_trail *list, const cases_audit_row *row) {
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, "- ");
    cases_words_put_time(builder, row->time_us);
    rows_literal(builder, " | ");
    cases_words_put_name(builder, list->roles, row->person);
    rows_literal(builder, " | ");
    if (row->rest == CASES_AUDIT_REST) {
        put_rest(builder, row);
        return;
    }
    rows_literal(builder, action_words[row->action < ACTIONS ? row->action : 0u]);
    put_target(builder, row);
    put_outcome(builder, row);
}

static void put_steps(rows *builder, uint32_t steps) {
    if (steps == 0u) return;
    rows_literal(builder, "House steps refused by the runtime, which answered no one: ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, steps);
    rows_literal(builder, ".\n");
}

static void put_reach(rows *builder, const cases_audit_trail *list) {
    const cases_audit_book *audit = list->audit;
    const cases_audit_want *want = &list->want;
    uint32_t held = cases_audit_held(audit, want->refused);
    if (held == 0u) return;
    rows_literal(builder, want->refused ? "Refused calls since " : "Allowed calls since ");
    cases_words_put_time(builder, cases_audit_newest(audit, want->refused, held - 1u)->first_us);
    rows_literal(builder, "; ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, cases_audit_older_calls(audit, want->refused));
    rows_literal(builder, " older entries are kept in the log");
    if (want->case_id != 0u && !want->refused) {
        rows_literal(builder, ", ");
        rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, cases_audit_older_of(audit, want->case_id));
        rows_literal(builder, " of them of this case");
    }
    rows_literal(builder, ".\n");
}

static void put_tail(rows *builder, const cases_audit_trail *list) {
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, "Showing ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, list->shown);
    rows_literal(builder, " of ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, list->total);
    rows_literal(builder, " audit rows, newest first");
    if (list->offset + list->shown < list->total) {
        rows_literal(builder, "; ask get_case_audit with offset ");
        rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, list->offset + list->shown);
        rows_literal(builder, " for more");
    }
    rows_literal(builder, ".\n");
    put_reach(builder, list);
    put_steps(builder, list->audit->steps_refused);
}

void cases_audit_fill_trail(rows *builder, const void *subject) {
    const cases_audit_trail *list = subject;
    const cases_audit_book *audit = list->audit;
    uint32_t held = cases_audit_held(audit, list->want.refused);
    uint32_t seen = 0;
    for (uint32_t back = 0; back < held && seen < list->offset + list->shown; back++) {
        const cases_audit_row *row = cases_audit_newest(audit, list->want.refused, back);
        if (row == NULL || !cases_audit_matches(row, &list->want)) continue;
        seen++;
        if (seen > list->offset) put_row(builder, list, row);
    }
    put_tail(builder, list);
}

void cases_audit_count_trail(cases_audit_trail *list) {
    const cases_audit_book *audit = list->audit;
    uint32_t held = cases_audit_held(audit, list->want.refused);
    for (uint32_t back = 0; back < held; back++) {
        const cases_audit_row *row = cases_audit_newest(audit, list->want.refused, back);
        if (row != NULL && cases_audit_matches(row, &list->want)) list->total++;
    }
    if (list->total > list->offset) list->shown = list->total - list->offset;
    if (list->shown > CASES_WORDS_PAGE) list->shown = CASES_WORDS_PAGE;
}

void cases_audit_read_trail(args_reader *reader, cases_audit_trail *list) {
    cases_audit_want *want = &list->want;
    uint64_t offset = 0;
    want->refused = cases_words_pick(reader, &show_choice) == SHOWN;
    want->case_id = cases_words_id(reader, "case", false);
    want->profile = cases_words_id(reader, "profile", false);
    want->person = cases_words_id(reader, "person", false);
    want->has_from = cases_words_day(reader, "from", &want->from) == ARGS_GIVEN;
    want->has_until = cases_words_day(reader, "until", &want->until) == ARGS_GIVEN;
    if (args_u64(reader, &offset_field, &offset) == ARGS_GIVEN) list->offset = core_at_most_u32(offset, CASES_AUDIT_ALLOWED_ROWS);
}
