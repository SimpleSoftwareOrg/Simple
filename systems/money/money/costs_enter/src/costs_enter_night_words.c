#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_enter/src/costs_enter_part.h"

typedef struct night_totals {
    int64_t cents;
    uint32_t known;
    uint32_t unknown;
    uint32_t investments;
} night_totals;

static void put_source_short(core_buf_t *text, const costs_source *source) {
    if (source->from == COSTS_FROM_NOTHING) {
        costs_words_text(text, "nothing");
        return;
    }
    if (source->from == COSTS_FROM_UNKNOWN) {
        costs_words_text(text, costs_enter_unknown_words(source->why));
        return;
    }
    if (source->estimated) costs_words_text(text, "about ");
    costs_enter_amount(text, source->cents + source->vat_cents);
    costs_words_text(text, " EUR");
    costs_words_text(text, costs_enter_from_words(source->from));
    if (source->from == COSTS_FROM_ENTRY) {
        costs_words_text(text, " (");
        costs_enter_entry_name(text, source->fact);
        costs_words_text(text, ")");
    }
    if (!source->counted) costs_words_text(text, ", not counted on a night that does not take place");
}

static void put_after_short(core_buf_t *text, const costs_enter_night_row *row) {
    if (row->said.state == MONEY_COSTS_ENTRY_ESTIMATED) costs_words_text(text, "about ");
    costs_enter_amount(text, row->said.amount_cents);
    costs_words_text(text, " EUR, VAT ");
    costs_words_percent(text, row->said.vat);
    costs_words_paid(text, row->said.paid);
    if (!row->after.counted) costs_words_text(text, ", not counted");
}

static void put_row_delta(core_buf_t *text, const costs_enter_night_row *row, night_totals *totals) {
    int64_t change;
    if (row->below) {
        totals->investments++;
        costs_words_text(text, " (investment)");
        return;
    }
    if (row->before.from == COSTS_FROM_UNKNOWN) {
        totals->unknown++;
        costs_words_text(text, " (was not known)");
        return;
    }
    change = costs_enter_counted_cents(&row->after) - costs_enter_counted_cents(&row->before);
    totals->cents += change;
    totals->known++;
    costs_words_text(text, " (");
    if (change > 0) costs_words_text(text, "+");
    costs_enter_amount(text, change);
    costs_words_text(text, " EUR)");
}

static void put_row_event(core_buf_t *text, const money_venue_venue *venue,
                          const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    const money_venue_event *known = money_venue_event_of(venue, event);
    costs_words_text(text, ", event ");
    if (known != NULL) {
        costs_words_text(text, "\"");
        core_buf_put_str(text, costs_words_stored(known->name, MONEY_VENUE_TEXT));
        costs_words_text(text, "\" (");
    } else {
        costs_words_text(text, "no longer in the calendar (");
    }
    costs_enter_digits(text, event);
    costs_words_text(text, ")");
}

static void put_row(costs_enter_night_call *call, const costs_enter_night_row *row, night_totals *totals) {
    core_buf_t *text = call->work.text;
    costs_words_text(text, "\n\"");
    core_buf_put_str(text, costs_words_name(call->work.input->book, row->line));
    costs_words_text(text, "\"");
    if (row->how == MONEY_COSTS_PER_PERSON_EVENT) put_row_event(text, call->work.input->venue, row->said.event);
    costs_words_text(text, ": ");
    put_source_short(text, &row->before);
    if (row->unchanged) {
        costs_words_text(text, " (unchanged).");
        return;
    }
    costs_words_text(text, " -> ");
    put_after_short(text, row);
    put_row_delta(text, row, totals);
    costs_words_text(text, ".");
}

static void put_unknown_note(core_buf_t *text, uint32_t unknown, const char *after) {
    if (unknown == 0) return;
    costs_words_text(text, " (");
    costs_words_number(text, unknown);
    costs_words_text(text, after);
}

static void put_totals(core_buf_t *text, const night_totals *totals) {
    if (totals->known == 0 && totals->unknown == 0) {
        costs_words_text(text, "\nInvestments do not change what is left of the night.");
        return;
    }
    costs_words_text(text, "\nTotal change: ");
    if (totals->known == 0) {
        costs_words_text(text, "not known");
        put_unknown_note(text, totals->unknown, " not known before).");
    } else {
        if (totals->cents > 0) costs_words_text(text, "+");
        costs_enter_amount(text, totals->cents);
        costs_words_text(text, " EUR without VAT.");
        put_unknown_note(text, totals->unknown, " not known before).");
    }
    if (totals->investments == 0) return;
    costs_words_text(text, "\nInvestments not in total: ");
    costs_words_number(text, totals->investments);
    costs_words_text(text, ".");
}

static void put_quiet_night(costs_enter_night_call *call) {
    costs_enter_call probe = {.work = call->work, .room = &call->state->room, .night = call->night};
    costs_night_cursor cursor = {.step = 0};
    const money_sales_shared_night *sales = money_sales_shared_night_of(call->work.input->sales, call->night);
    if (costs_enter_next_event(&probe, call->night, &cursor)) return;
    if (sales != NULL && sales->source != MONEY_SOURCE_NONE) return;
    costs_words_text(call->work.text, "\nThat night has neither an event nor sales; they are entered all the same.");
}

void costs_enter_night_describe(costs_enter_night_call *call) {
    core_buf_t *text = call->work.text;
    night_totals totals = {0};
    core_buf_truncate(text, 0);
    costs_words_text(text, "Costs for ");
    costs_words_day(text, call->night);
    costs_words_text(text, ".");
    for (uint32_t index = 0; index < call->count; index++) put_row(call, &call->state->rows[index], &totals);
    put_totals(text, &totals);
    put_quiet_night(call);
}

static void newest_facts(const costs_enter_night_call *call, uint32_t *max_line, uint32_t *max_entry) {
    const costs_book *book = call->work.input->book;
    *max_line = 0;
    *max_entry = 0;
    for (uint32_t index = 0; index < call->count; index++) {
        uint32_t line = call->state->rows[index].line;
        uint32_t line_fact = book->line[line - 1].fact;
        uint32_t entry_fact = costs_entry_newest(book, line);
        if (line_fact > *max_line) *max_line = line_fact;
        if (entry_fact > *max_entry) *max_entry = entry_fact;
    }
}

static bool has_event_row(const costs_enter_night_call *call) {
    for (uint32_t index = 0; index < call->count; index++) {
        if (call->state->rows[index].how == MONEY_COSTS_PER_PERSON_EVENT) return true;
    }
    return false;
}

static void look(costs_enter_night_call *call, int64_t seen) {
    call->work.plan->outcome = MONEY_OUTCOME_READ;
    costs_words_text(call->work.text, "\nNothing is changed yet. To do it, call again with confirm true and seen ");
    costs_words_number(call->work.text, (uint64_t)seen);
    if (has_event_row(call)) costs_words_text(call->work.text, " and event digits for each per-event row");
    costs_words_text(call->work.text, ".");
}

static void newer(costs_enter_night_call *call, uint32_t max_line, uint32_t max_entry) {
    costs_ask_refuse(&call->work, "not the newest state. Meanwhile ");
    if (max_entry != 0) {
        costs_enter_entry_name(call->work.text, max_entry);
        costs_words_text(call->work.text, " is the newest entry of these lines, and ");
    } else {
        costs_words_text(call->work.text, "no entry was made; ");
    }
    costs_words_change(call->work.text, call->work.input->book, max_line);
    costs_words_text(call->work.text, " is the newest change. Look again without confirm. Nothing changed.");
}

static uint32_t copy_changed(const costs_enter_night_call *call, uint32_t *first) {
    costs_ask_plan *plan = call->work.plan;
    uint32_t written = 0;
    *first = 0;
    for (uint32_t index = 0; index < call->count; index++) {
        const costs_enter_night_row *row = &call->state->rows[index];
        if (row->unchanged) continue;
        if (written == 0) *first = row->said.fact;
        plan->entries[written] = row->said;
        written++;
    }
    return written;
}

static void write_entries(costs_enter_night_call *call) {
    costs_ask_plan *plan = call->work.plan;
    uint32_t first = 0;
    uint32_t written = copy_changed(call, &first);
    plan->outcome = MONEY_OUTCOME_CHANGED;
    plan->kind = MONEY_COSTS_ENTRY_SET;
    plan->count = written;
    plan->tail = call->reason;
    costs_words_text(call->work.text, written == 1 ? "\nDone: entry " : "\nDone: entries ");
    costs_words_number(call->work.text, first);
    if (written > 1) {
        costs_words_text(call->work.text, " to ");
        costs_words_number(call->work.text, first + written - 1u);
    }
    costs_words_text(call->work.text, ".");
}

static bool refuse_row_event(costs_enter_night_call *call, const costs_enter_night_row *row) {
    costs_enter_call *sub = &call->state->scratch_call;
    sub->work = call->work;
    sub->line = row->line;
    costs_ask_refuse(&call->work, "\"");
    core_buf_put_str(call->work.text, costs_words_name(call->work.input->book, row->line));
    costs_words_text(call->work.text, "\": confirm needs event, the 8 digits the look before gave. There is now:");
    costs_enter_choice(sub, row->said.event);
    costs_words_text(call->work.text, "\nLook again without confirm. Nothing changed.");
    return false;
}

static bool rows_sure(costs_enter_night_call *call) {
    for (uint32_t index = 0; index < call->count; index++) {
        const costs_enter_night_row *row = &call->state->rows[index];
        if (row->how != MONEY_COSTS_PER_PERSON_EVENT) continue;
        if (!costs_enter_digits_are(row->said.event, row->event_given)) return refuse_row_event(call, row);
    }
    return true;
}

void costs_enter_night_settle(costs_enter_night_call *call) {
    uint32_t max_line = 0;
    uint32_t max_entry = 0;
    int64_t seen;
    newest_facts(call, &max_line, &max_entry);
    seen = (int64_t)max_line + max_entry;
    if (!call->work.confirmed) {
        look(call, seen);
    } else if (!call->work.has_seen) {
        costs_ask_refuse(&call->work, "confirm needs seen, the number the look before gave. Nothing changed.");
    } else if (call->work.seen != seen) {
        newer(call, max_line, max_entry);
    } else if (rows_sure(call)) {
        write_entries(call);
    }
}
