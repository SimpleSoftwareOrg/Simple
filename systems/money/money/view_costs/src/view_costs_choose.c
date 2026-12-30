#include <string.h>

#include "systems/money/money/view_costs/src/view_costs_part.h"

static bool says_nothing(const costs_night_row *row) {
    return !row->known && row->cents == 0;
}

static uint64_t size_of(int64_t cents) {
    return cents < 0 ? UINT64_C(0) - (uint64_t)cents : (uint64_t)cents;
}

static bool comes_before(const costs_night_row *row, const costs_night_row *other) {
    if (row->known != other->known) return !row->known;
    return size_of(row->cents) > size_of(other->cents);
}

static uint32_t first_of_the_rest(const costs_night *night, const view_costs_choice *choice, bool below) {
    uint32_t first = night->n_rows;
    for (uint32_t index = 0; index < night->n_rows; index++) {
        const costs_night_row *row = &night->row[index];
        if (row->below != below || choice->whole[index] || (!below && says_nothing(row))) continue;
        if (first == night->n_rows || comes_before(row, &night->row[first])) first = index;
    }
    return first;
}

static void choose_whole(const costs_night *night, view_costs_choice *choice, bool below) {
    uint32_t most = below ? VIEW_COSTS_BELOW_MOST : VIEW_COSTS_LINES_MOST;
    for (uint32_t count = 0; count < most; count++) {
        uint32_t index = first_of_the_rest(night, choice, below);
        if (index == night->n_rows) return;
        choice->whole[index] = true;
    }
}

bool view_costs_is_short(const view_costs_sheet_read *read, uint32_t index) {
    const view_costs_choice *choice = &read->scratch->choice;
    if (choice->whole[index]) return false;
    return !choice->gap[index] || !says_nothing(&read->scratch->reckoned.row[index]);
}

void view_costs_choose(const costs_night *night, view_costs_choice *choice) {
    uint32_t gaps = 0;
    memset(choice, 0, sizeof *choice);
    for (uint32_t index = 0; index < night->n_rows && gaps < VIEW_COSTS_GAPS_MOST; index++) {
        choice->gap[index] = !night->row[index].known && !night->row[index].below;
        if (choice->gap[index]) gaps++;
    }
    choose_whole(night, choice, false);
    choose_whole(night, choice, true);
}
