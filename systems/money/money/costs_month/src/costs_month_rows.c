#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_month/src/costs_month_part.h"

void costs_month_add_below(costs_month *out, const costs_night_row *row) {
    costs_month_below *below;
    int64_t sum = 0;
    if (row->line == 0 || row->line > COSTS_LINES_CAP) return;
    below = &out->below[row->line - 1];
    if (below->line == 0) *below = (costs_month_below){.line = row->line, .known = true};
    if (!row->known) below->known = false;
    if (row->estimated) below->estimated = true;
    if (__builtin_add_overflow(below->cents, row->cents, &sum)) {
        below->known = false;
        below->cents = 0;
        return;
    }
    below->cents = sum;
}

static void keep_row(costs_month *out, const costs_night_row *row) {
    if (row->below) {
        costs_month_add_below(out, row);
        return;
    }
    out->row[out->n_rows] = *row;
    out->n_rows++;
    costs_month_add(out, &out->month_cents, row->cents);
    if (row->estimated) out->estimated = true;
    if (row->why == COSTS_NIGHT_WHY_OVERFLOW) out->gaps |= COSTS_MONTH_GAP_OVERFLOW;
    if (row->known) return;
    out->gaps |= COSTS_MONTH_GAP_MONTH_COST;
    out->n_unknown_rows++;
}

static costs_night_row missing_row(const costs_book *book, uint32_t line) {
    return (costs_night_row){.line = line, .places = 1, .how = MONEY_COSTS_PER_MONTH, .from = COSTS_FROM_UNKNOWN,
                             .why = COSTS_WHY_NOT_KNOWN, .below = costs_below_result(&book->line[line - 1])};
}

void costs_month_take_rows(const costs_month_input *input, costs_month_scratch *scratch, costs_month *out) {
    costs_night_input one = {.book = input->book, .venue = input->venue, .sales = input->sales, .picked = &scratch->picked, .day = input->first};
    costs_month_gather_said(input->book, input->first, &scratch->said);
    for (uint32_t line = 1; line <= input->book->n_lines && line <= COSTS_LINES_CAP; line++) {
        costs_night_row row;
        if (!costs_night_month_row(&one, line, &row)) {
            if (!costs_month_amount_missing(&scratch->said, input->book, line, input->first)) continue;
            row = missing_row(input->book, line);
        }
        keep_row(out, &row);
    }
}
