#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_night/src/costs_night_part.h"

typedef struct row_taking {
    costs_night_row row;
    const costs_night_scratch *scratch;
} row_taking;

static void not_known(costs_night_row *row, uint8_t why) {
    if (row->why == COSTS_WHY_NONE) row->why = why;
    row->known = false;
}

static bool entered(const costs_source *source) {
    return source->from == COSTS_FROM_BILL || source->from == COSTS_FROM_ENTRY;
}

static bool fed_by_shifts(const row_taking *taking, const costs_source *source) {
    if (taking->scratch == NULL || !taking->scratch->over || taking->row.how == MONEY_COSTS_SHARE_OF_DOOR) return false;
    if (taking->row.how == MONEY_COSTS_PER_PERSON_EVENT) return false;
    return !entered(source);
}

static void add_counted(costs_night_row *row, const costs_source *source) {
    int64_t cents = 0;
    int64_t told = 0;
    int64_t vat = 0;
    uint64_t number = 0;
    if (__builtin_add_overflow(row->cents, source->cents, &cents) ||
        __builtin_add_overflow(row->entered_cents, entered(source) ? source->cents : 0, &told) ||
        __builtin_add_overflow(row->vat_cents, source->vat_cents, &vat) ||
        __builtin_add_overflow(row->number, source->number, &number)) {
        not_known(row, COSTS_NIGHT_WHY_OVERFLOW);
        return;
    }
    row->cents = cents;
    row->entered_cents = told;
    row->vat_cents = vat;
    row->number = number;
    if (source->estimated) row->estimated = true;
}

static void take_place(void *context, const costs_night_place *place) {
    row_taking *taking = context;
    const costs_source *source = &place->source;
    costs_night_row *row = &taking->row;
    uint8_t from = source->from;
    row->flags |= source->flags;
    if (row->places != 0 && row->from != from) from = COSTS_NIGHT_FROM_SEVERAL;
    row->from = from;
    row->places++;
    if (fed_by_shifts(taking, source)) not_known(row, COSTS_NIGHT_WHY_LIMIT);
    else if (source->from == COSTS_FROM_UNKNOWN) not_known(row, source->why);
    else if (source->counted) add_counted(row, source);
    else row->flags |= COSTS_NIGHT_FLAG_LEFT_OUT;
}

static void add_to_sum(int64_t *sum, bool *known, int64_t cents) {
    int64_t next = 0;
    if (!*known) return;
    if (__builtin_add_overflow(*sum, cents, &next)) {
        *known = false;
        *sum = 0;
        return;
    }
    *sum = next;
}

static void count_row(costs_night *out, const costs_night_row *row) {
    if (row->below) {
        add_to_sum(&out->below_cents, &out->below_known, row->cents);
        if (!row->known) out->n_below_unknown++;
        return;
    }
    add_to_sum(&out->cost_cents, &out->cost_known, row->cents);
    if (!row->known) out->n_unknown++;
    if (row->estimated) out->n_estimated++;
}

void costs_night_take_rows(const costs_night_input *input, costs_night_scratch *scratch, costs_night *out) {
    for (uint32_t line = 1; line <= input->book->n_lines && line <= COSTS_LINES_CAP; line++) {
        const costs_line *said = &input->book->line[line - 1];
        row_taking taking = {.row = {.line = line, .how = said->how, .known = true, .below = costs_below_result(said)},
                             .scratch = scratch};
        costs_night_walk walk = {.input = input, .scratch = scratch, .line = line, .visit = take_place, .context = &taking};
        costs_night_walk_line(&walk);
        if (taking.row.places == 0) continue;
        out->row[out->n_rows] = taking.row;
        out->n_rows++;
        count_row(out, &taking.row);
    }
}

bool costs_night_month_row(const costs_night_input *input, uint32_t line, costs_night_row *row) {
    row_taking taking = {.row = {.line = line, .known = true}};
    costs_night_walk walk = {.input = input, .line = line, .visit = take_place, .context = &taking};
    if (line == 0 || line > input->book->n_lines || line > COSTS_LINES_CAP) return false;
    if (input->book->line[line - 1].how != MONEY_COSTS_PER_MONTH) return false;
    taking.row.how = MONEY_COSTS_PER_MONTH;
    taking.row.below = costs_below_result(&input->book->line[line - 1]);
    costs_night_walk_month(&walk);
    if (taking.row.places == 0) return false;
    *row = taking.row;
    return true;
}
