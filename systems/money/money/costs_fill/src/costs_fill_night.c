#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/money/money/costs_fill/src/costs_fill_part.h"

enum { COSTS_FILL_NIGHT_OPEN_ROOM = 160 };

static int32_t night_day_of(const costs_fill_call *call, const costs_gap *gap) {
    for (uint32_t offset = 0u; offset < COSTS_MONTH_NIGHTS_CAP; offset++) {
        if ((gap->nights & (1u << offset)) != 0u) return call->first + (int32_t)offset;
    }
    return call->first;
}

static bool night_line_priced(const costs_fill_call *call, uint32_t line, int32_t day) {
    costs_fit_ask ask = {.book = call->work.input->book, .venue = call->work.input->venue,
                         .line = line, .day = day, .month_last = call->last};
    return costs_gaps_priced(&ask);
}

static bool night_place_filled(const costs_book *book, uint32_t line, int32_t day,
                               const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    costs_place place = {.line = line, .day = day, .part = 0u};
    uint32_t bill_fact = 0u;
    memcpy(place.event, event, MONEY_COSTS_ID_BYTES);
    return costs_entered(book, &place) != NULL || costs_billed(book, &place, &bill_fact) != NULL;
}

static bool night_line_vat_known(const costs_fill_call *call, uint32_t line, int32_t day) {
    costs_fit_ask ask = {.book = call->work.input->book, .venue = call->work.input->venue,
                         .line = line, .day = day, .month_last = call->last};
    costs_night_cursor cursor = {.step = 0u};
    bool checked = false;
    if (call->work.input->book->line[line - 1u].how != MONEY_COSTS_PER_PERSON_EVENT) {
        return costs_gaps_vat_of(&ask, NULL, NULL);
    }
    while (costs_night_next_event(call->work.input->venue, day, &cursor, &call->state->seen_event)) {
        const costs_night_event *met = &call->state->seen_event;
        if (met->cancelled || night_place_filled(call->work.input->book, line, day, met->held.identity)) continue;
        ask.only_event = met->held.identity;
        checked = true;
        if (!costs_gaps_vat_of(&ask, NULL, NULL)) return false;
    }
    return checked ? true : costs_gaps_vat_of(&ask, NULL, NULL);
}

static bool night_item_wants_number(const costs_fill_call *call, uint32_t line, int32_t day) {
    uint8_t how = call->work.input->book->line[line - 1u].how;
    if (how != MONEY_COSTS_PER_HOUR && how != MONEY_COSTS_PER_PERSON_NIGHT &&
        how != MONEY_COSTS_PER_PERSON_EVENT) return false;
    return night_line_priced(call, line, day);
}

static bool night_item_fits(costs_fill_call *call, uint32_t index, uint32_t line, const costs_fill_gap_item *item) {
    bool hourly = call->work.input->book->line[line - 1u].how == MONEY_COSTS_PER_HOUR;
    if (night_item_wants_number(call, line, call->gap_night_day)) {
        if (!item->has_number) {
            costs_fill_refuse_row(call, index, line,
                                  hourly ? "for this line give number (hours, 0 to 216 in quarters)."
                                         : "for this line give number (people, 0 to 9).");
            return false;
        }
        return costs_fill_number_fits(call, index, line, item);
    }
    if (item->has_amount) return true;
    costs_fill_refuse_row(call, index, line, "for this line give amount.");
    return false;
}

static void record_open_lines(costs_fill_call *call, const costs_gap *gap, const bool answered[COSTS_GAP_LINES_MAX]) {
    call->state->gap_open_count = 0u;
    for (uint32_t slot = 0u; slot < gap->n_lines && slot < COSTS_GAP_LINES_MAX; slot++) {
        if (answered[slot]) continue;
        call->state->gap_open_lines[call->state->gap_open_count] = gap->line[slot];
        call->state->gap_open_count++;
    }
}

static bool add_night_item_row(costs_fill_call *call, uint32_t line, const costs_fill_gap_item *item) {
    uint8_t how = call->work.input->book->line[line - 1u].how;
    costs_fill_row row = {.line = line, .day = call->gap_night_day, .how = how};
    if (item->has_vat) {
        row.has_vat = true;
        row.vat = item->vat;
    }
    if (item->has_amount) {
        row.has_amount = true;
        row.said.amount_cents = item->amount;
    } else {
        row.has_number = true;
        row.said.has_number = 1;
        row.said.number = item->number;
    }
    row.vat_shared_ok = how == MONEY_COSTS_PER_PERSON_EVENT &&
                        !night_line_vat_known(call, line, call->gap_night_day);
    return costs_fill_add_line_rows(call, &row);
}

static uint32_t night_slot_of(const costs_gap *gap, uint32_t line) {
    uint32_t count = gap->n_lines < COSTS_GAP_LINES_MAX ? gap->n_lines : COSTS_GAP_LINES_MAX;
    for (uint32_t slot = 0u; slot < count; slot++) {
        if (gap->line[slot] == line) return slot;
    }
    return COSTS_GAP_LINES_MAX;
}

static bool refuse_line_not_asked(costs_fill_call *call, uint32_t index, uint32_t line) {
    bool known = line <= call->work.input->book->n_lines;
    costs_fill_refuse_row(call, index, known ? line : 0u, "this line is not asked any more for this night. Look at the page again.");
    return false;
}

static bool expand_night_answers(costs_fill_call *call, const costs_gap *gap, const costs_fill_gap_answer *answer) {
    bool answered[COSTS_GAP_LINES_MAX] = {false};
    for (uint32_t index = 0u; index < answer->item_count; index++) {
        const costs_fill_gap_item *item = &answer->items[index];
        uint32_t line = item->place;
        uint32_t slot = night_slot_of(gap, line);
        if (slot >= COSTS_GAP_LINES_MAX) return refuse_line_not_asked(call, index, line);
        if (!night_item_fits(call, index, line, item)) return false;
        answered[slot] = true;
        if (!add_night_item_row(call, line, item)) return false;
    }
    record_open_lines(call, gap, answered);
    return true;
}

static bool add_night_usual_row(costs_fill_call *call, uint32_t line) {
    costs_fit_ask ask = {.book = call->work.input->book, .venue = call->work.input->venue,
                         .line = line, .day = call->gap_night_day, .month_last = call->last};
    costs_fit_suggestion suggested = costs_gaps_suggest(&ask);
    uint32_t usual_number = 0u;
    costs_fill_row row;
    if (!suggested.known || !core_narrow_u32(suggested.number, &usual_number)) return false;
    row = (costs_fill_row){.line = line, .day = call->gap_night_day,
                           .how = call->work.input->book->line[line - 1u].how,
                           .has_number = true, .from_gap_usual = true,
                           .gap_since_day = suggested.since_day,
                           .said = {.has_number = 1, .number = usual_number,
                                    .amount_cents = suggested.cents}};
    return costs_fill_add_line_rows(call, &row);
}

static bool expand_night_usual(costs_fill_call *call, const costs_gap *gap) {
    bool answered[COSTS_GAP_LINES_MAX] = {false};
    uint32_t filled = 0u;
    for (uint32_t slot = 0u; slot < gap->n_lines && slot < COSTS_GAP_LINES_MAX; slot++) {
        uint32_t line = gap->line[slot];
        if (!add_night_usual_row(call, line)) {
            if (args_failing(call->work.input->reader) || call->work.plan->outcome == MONEY_OUTCOME_REFUSED) return false;
            continue;
        }
        answered[slot] = true;
        filled++;
    }
    if (filled == 0u) {
        costs_ask_refuse(&call->work, "this gap has no usual suggestion. Nothing changed.");
        return false;
    }
    record_open_lines(call, gap, answered);
    return true;
}

bool costs_fill_expand_night(costs_fill_call *call, const costs_gap *gap, const costs_fill_gap_answer *answer) {
    call->gap_night_day = night_day_of(call, gap);
    call->gap_vat_known = gap->vat_known;
    if (answer->has_usual) return expand_night_usual(call, gap);
    return expand_night_answers(call, gap, answer);
}

typedef struct night_event_ref {
    const money_venue_event *calendar;
    int64_t start_utc;
    uint8_t identity[MONEY_VENUE_ID_BYTES];
} night_event_ref;

typedef struct night_events_seen {
    night_event_ref first;
    night_event_ref second;
    uint32_t count;
} night_events_seen;

static bool event_before(const money_venue_shifts_event *candidate, const night_event_ref *held) {
    if (candidate->start_utc != held->start_utc) return candidate->start_utc < held->start_utc;
    return memcmp(candidate->identity, held->identity, MONEY_VENUE_ID_BYTES) < 0;
}

static night_event_ref event_ref_of(const money_venue_shifts_event *event) {
    night_event_ref ref = {.calendar = event->calendar, .start_utc = event->start_utc};
    memcpy(ref.identity, event->identity, MONEY_VENUE_ID_BYTES);
    return ref;
}

static void note_event(night_events_seen *seen, const money_venue_shifts_event *event) {
    if (seen->count == 0u || event_before(event, &seen->first)) {
        seen->second = seen->first;
        seen->first = event_ref_of(event);
    } else if (seen->count == 1u || event_before(event, &seen->second)) {
        seen->second = event_ref_of(event);
    }
    seen->count++;
}

static void put_event_label(core_buf_t *text, const night_event_ref *event) {
    size_t len = 0u;
    while (event->calendar != NULL && len < MONEY_VENUE_TEXT && event->calendar->name[len] != '\0') len++;
    if (len == 0u) {
        costs_words_text(text, "an event without a name");
        return;
    }
    core_buf_put(text, event->calendar->name, len);
}

enum { NIGHT_EVENTS_NAMED = 2 };

static void put_night_events(core_buf_t *text, const night_events_seen *seen) {
    if (seen->count == 0u) {
        costs_words_text(text, " (no event in the calendar).");
        return;
    }
    costs_words_text(text, " (");
    put_event_label(text, &seen->first);
    if (seen->count == NIGHT_EVENTS_NAMED) {
        costs_words_text(text, ", ");
        put_event_label(text, &seen->second);
    } else if (seen->count > NIGHT_EVENTS_NAMED) {
        costs_words_text(text, " and ");
        costs_words_number(text, seen->count - 1u);
        costs_words_text(text, " more");
    }
    costs_words_text(text, ").");
}

void costs_fill_night_head(costs_fill_call *call, const char *head) {
    costs_night_cursor cursor = {.step = 0u};
    night_events_seen seen = {0};
    core_buf_t *text = call->work.text;
    core_buf_truncate(text, 0);
    if (head != NULL) costs_words_text(text, head);
    costs_words_text(text, "Night ");
    costs_words_day(text, call->gap_night_day);
    while (costs_night_next_event(call->work.input->venue, call->gap_night_day, &cursor, &call->state->seen_event)) {
        if (!call->state->seen_event.cancelled) note_event(&seen, &call->state->seen_event.held);
    }
    put_night_events(text, &seen);
}

void costs_fill_night_open(costs_fill_call *call) {
    core_buf_t *text = call->work.text;
    if (call->state->gap_open_count == 0u) return;
    if (core_buf_len(text) + COSTS_FILL_NIGHT_OPEN_ROOM > text->cap) return;
    costs_words_text(text, "\nStays open: ");
    for (uint32_t index = 0u; index < call->state->gap_open_count; index++) {
        if (index > 0u) costs_words_text(text, ", ");
        core_buf_put_str(text, costs_words_name(call->work.input->book, call->state->gap_open_lines[index]));
    }
    costs_words_text(text, ".");
}
