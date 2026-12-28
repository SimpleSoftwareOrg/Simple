#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_night/src/costs_night_part.h"

typedef struct places_taking {
    costs_night_list into;
    size_t count;
} places_taking;

void costs_night_pick(const costs_book *book, int32_t day, costs_picked *picked) {
    costs_pick(book, day, day, picked);
}

static void decide_left(costs_night *out) {
    if (out->income.state == COSTS_NIGHT_SALES_ABSENT) out->reasons |= COSTS_NIGHT_LEFT_NO_SALES;
    if (out->income.state == COSTS_NIGHT_SALES_NO_VAT) out->reasons |= COSTS_NIGHT_LEFT_NO_VAT;
    if (out->n_unknown != 0) out->reasons |= COSTS_NIGHT_LEFT_UNKNOWN_ROW;
    if (out->n_loose != 0) out->reasons |= COSTS_NIGHT_LEFT_LOOSE_SHIFT;
    if (!out->cost_known) out->reasons |= COSTS_NIGHT_LEFT_OVERFLOW;
    if (out->reasons != 0) return;
    if (__builtin_sub_overflow(out->income.net_cents, out->cost_cents, &out->left_cents)) {
        out->left_cents = 0;
        out->reasons |= COSTS_NIGHT_LEFT_OVERFLOW;
        return;
    }
    out->left_known = true;
}

void costs_night_reckon(const costs_night_input *input, costs_night_scratch *scratch, costs_night *out) {
    memset(out, 0, sizeof *out);
    out->cost_known = true;
    out->below_known = true;
    out->has_lines = input->book->n_lines != 0;
    if (!costs_night_day_fits(input->day)) {
        out->reasons = COSTS_NIGHT_LEFT_LIMIT | COSTS_NIGHT_LEFT_NO_SALES;
        return;
    }
    costs_night_gather(input, scratch);
    costs_night_take_income(input, out);
    costs_night_take_rows(input, scratch, out);
    costs_night_take_loose(input, scratch, out);
    if (scratch->over) out->reasons |= COSTS_NIGHT_LEFT_LIMIT;
    decide_left(out);
}

static void keep_place(void *context, const costs_night_place *place) {
    places_taking *taking = context;
    if (taking->count < taking->into.cap) taking->into.place[taking->count] = *place;
    taking->count++;
}

size_t costs_night_places(const costs_night_input *input, costs_night_scratch *scratch, uint32_t line,
                          costs_night_list *list) {
    places_taking taking = {.count = 0};
    costs_night_walk walk = {.input = input, .scratch = scratch, .line = line, .visit = keep_place, .context = &taking};
    if (list != NULL && list->place != NULL) taking.into = *list;
    if (!costs_night_day_fits(input->day)) return 0;
    costs_night_gather(input, scratch);
    costs_night_walk_line(&walk);
    return taking.count;
}
