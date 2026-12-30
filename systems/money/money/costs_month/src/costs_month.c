#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_month/src/costs_month_part.h"

enum { COSTS_MONTH_SHORTEST = 28 };

int32_t costs_month_last(int32_t first) {
    int32_t next = first + COSTS_MONTH_SHORTEST;
    while (next - first < COSTS_MONTH_NIGHTS_CAP && !costs_month_start(next)) next++;
    return next - 1;
}

static void compact_below(costs_month *out) {
    uint32_t used = 0;
    for (uint32_t index = 0; index < COSTS_LINES_CAP; index++) {
        if (out->below[index].line == 0) continue;
        out->below[used] = out->below[index];
        used++;
    }
    memset(&out->below[used], 0, (size_t)(COSTS_LINES_CAP - used) * sizeof out->below[0]);
    out->n_below = used;
}

static bool month_fits(int32_t first) {
    return first >= 0 && first <= COSTS_MONTH_DAY_MAX && costs_month_start(first);
}

void costs_month_reckon(const costs_month_input *input, costs_month_scratch *scratch, costs_month *out) {
    memset(out, 0, sizeof *out);
    if (!month_fits(input->first)) {
        out->gaps = COSTS_MONTH_GAP_LIMIT;
        return;
    }
    out->has_lines = input->book->n_lines != 0;
    out->begun = input->first <= input->tonight;
    out->open = input->tonight <= costs_month_last(input->first);
    out->sums_known = out->begun;
    out->net_known = out->begun;
    costs_pick(input->book, input->first, costs_month_last(input->first), &scratch->picked);
    costs_month_take_nights(input, scratch, out);
    if (!out->begun) return;
    costs_month_take_rows(input, scratch, out);
    compact_below(out);
    costs_month_decide(input, out);
}
