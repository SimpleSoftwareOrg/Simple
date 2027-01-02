#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_gaps/src/costs_gaps_part.h"

enum { COSTS_GAPS_SAID_UNTIL = 1, COSTS_GAPS_SAID_LATER = 2, COSTS_GAPS_HALVES = 2 };

static void note_said(const costs_gaps_span *span, uint32_t line, int32_t day) {
    if (line == 0 || line > COSTS_LINES_CAP) return;
    span->scratch->said.line[line - 1] |= day > span->last ? COSTS_GAPS_SAID_LATER : COSTS_GAPS_SAID_UNTIL;
}

static void note_rates(const costs_gaps_span *span) {
    const costs_book *book = span->input->book;
    for (uint32_t index = 0; index < book->n_rates && index < COSTS_RATES_CAP; index++) {
        const money_costs_rate_set *rate = &book->rate[index].said;
        if (rate->state != MONEY_COSTS_RATE_IS_SET || !costs_rate_stands(book, rate)) continue;
        note_said(span, rate->line, rate->since_day);
    }
}

static void mark_replaced(const costs_gaps_span *span, uint32_t index) {
    const costs_book *book = span->input->book;
    const money_costs_entry_set *entry = &book->entry[index].said;
    uint32_t low = 0;
    uint32_t high = index;
    if (entry->replaces == 0u) return;
    while (low < high) {
        uint32_t middle = low + (high - low) / COSTS_GAPS_HALVES;
        if (book->entry[middle].said.fact < entry->replaces) low = middle + 1u;
        else high = middle;
    }
    if (low >= index || book->entry[low].said.fact != entry->replaces) return;
    if (book->entry[low].said.line != entry->line) return;
    span->scratch->said.replaced[low] = true;
}

static void note_entries(const costs_gaps_span *span) {
    const costs_book *book = span->input->book;
    uint32_t count = book->n_entries < COSTS_ENTRIES_CAP ? book->n_entries : COSTS_ENTRIES_CAP;
    for (uint32_t done = 0; done < count; done++) {
        uint32_t index = count - 1u - done;
        const money_costs_entry_set *entry = &book->entry[index].said;
        mark_replaced(span, index);
        if (entry->state == MONEY_COSTS_ENTRY_TAKEN_BACK) continue;
        if (!span->scratch->said.replaced[index]) note_said(span, entry->line, entry->day);
    }
}

static void note_bills(const costs_gaps_span *span) {
    const costs_book *book = span->input->book;
    for (uint32_t index = 0; index < book->n_bills && index < COSTS_BILLS_CAP; index++) {
        const costs_bill *bill = &book->bill[index];
        if (bill->withdrawn_by != 0u) continue;
        for (uint32_t row = 0; row < bill->said.count && row < MONEY_COSTS_ROWS_MAX; row++) {
            note_said(span, bill->said.line, bill->rows[row].day);
        }
    }
}

static bool amount_missing(const costs_gaps_span *span, uint32_t line) {
    const costs_book *book = span->input->book;
    uint8_t flags = span->scratch->said.line[line - 1];
    if ((flags & COSTS_GAPS_SAID_UNTIL) != 0u) return true;
    return (flags & COSTS_GAPS_SAID_LATER) == 0u && book->line[line - 1].added_day <= span->last;
}

static void add_bill_gap(const costs_gaps_span *span, costs_gaps *out, uint32_t line, const costs_rate_answer *estimate) {
    costs_gap gap = {.entries = 1u, .line = {line}, .kind = COSTS_GAP_BILL, .n_lines = 1};
    if (estimate != NULL) {
        gap.each_cents = estimate->amount;
        gap.since_day = estimate->since_day;
        gap.suggested = true;
    }
    gap.vat_known = costs_gaps_vat_known(span, &gap);
    costs_gaps_key(gap.key, "bill-", line, false);
    costs_gaps_insert(out, &gap);
}

static void check_estimate(const costs_gaps_span *span, uint32_t line, const costs_night_row *row, costs_gaps *out) {
    costs_when when = {.day = span->input->first};
    costs_rate_answer rate;
    if (span->input->tonight <= span->last || row->from != COSTS_FROM_RATE || !row->estimated) return;
    rate = costs_rate_for(span->input->book, line, &when);
    if (rate.kind == COSTS_RATE_AMOUNT && rate.estimated) add_bill_gap(span, out, line, &rate);
}

static void check_line(const costs_gaps_span *span, uint32_t line, costs_gaps *out) {
    const costs_book *book = span->input->book;
    costs_night_input one = {.book = book, .venue = span->input->venue, .sales = span->input->sales,
                             .picked = &span->scratch->picked, .day = span->input->first};
    costs_night_row row;
    if (book->line[line - 1].how != MONEY_COSTS_PER_MONTH || costs_comes_once(book, line)) return;
    if (costs_below_result(&book->line[line - 1]) || costs_line_ended(book, line, span->input->first)) return;
    if (!costs_night_month_row(&one, line, &row)) {
        if (amount_missing(span, line)) add_bill_gap(span, out, line, NULL);
    } else if (costs_gaps_row_missing(&row)) {
        add_bill_gap(span, out, line, NULL);
    } else {
        check_estimate(span, line, &row, out);
    }
}

void costs_gaps_take_bills(const costs_gaps_span *span, costs_gaps *out) {
    memset(&span->scratch->said, 0, sizeof span->scratch->said);
    note_rates(span);
    note_entries(span);
    note_bills(span);
    for (uint32_t line = 1; line <= span->input->book->n_lines && line <= COSTS_LINES_CAP; line++) {
        check_line(span, line, out);
    }
}
