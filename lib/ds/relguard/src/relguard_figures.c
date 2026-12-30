#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/relguard/relguard.h"
#include "lib/ds/relguard/src/relguard_internal.h"

enum { SEARCH_HALVES = 2 };

static uint32_t slot_of(const relguard *guard, const char *name) {
    uint32_t slot = 0;
    while (slot < guard->figure_count && strncmp(guard->figures[slot].name, name, RELGUARD_NAME) != 0) slot++;
    return slot;
}

const relguard_figure *relguard_find(const relguard *guard, const char *name) {
    uint32_t slot = slot_of(guard, name);
    return slot < guard->figure_count ? &guard->figures[slot] : NULL;
}

relguard_figure *relguard_enter(relguard *guard, const char *name) {
    uint32_t slot = slot_of(guard, name);
    relguard_figure *figure = &guard->figures[slot];
    if (slot < guard->figure_count) return figure;
    memset(figure, 0, sizeof *figure);
    for (uint32_t index = 0; index < RELGUARD_NAME && name[index] != 0; index++) figure->name[index] = name[index];
    figure->factor = guard->rule.worse_factor;
    figure->least_total = guard->rule.worse_total;
    guard->figure_count++;
    return figure;
}

static bool may_enter(const relguard *guard, const relguard_row *row) {
    const relguard_figure *known = relguard_find(guard, row->name);
    if (row->name[0] == 0 || row->cases > row->total) return false;
    if (known == NULL) return guard->figure_count < RELGUARD_FIGURES;
    return row->total <= UINT32_MAX - known->sums[row->side != RELGUARD_OLD].total;
}

bool relguard_figure_add(relguard *guard, const relguard_row *row) {
    relguard_sum *sum;
    if (!may_enter(guard, row)) return false;
    sum = &relguard_enter(guard, row->name)->sums[row->side != RELGUARD_OLD];
    sum->cases += row->cases;
    sum->total += row->total;
    return true;
}

uint32_t relguard_smaller_total(const relguard_figure *figure) {
    uint32_t before = figure->sums[RELGUARD_OLD].total;
    uint32_t now = figure->sums[RELGUARD_NEW].total;
    return before < now ? before : now;
}

static uint64_t cases_at(const relguard_figure *figure, uint32_t factor, bool over) {
    relguard_sum before = figure->sums[RELGUARD_OLD];
    uint64_t product = (uint64_t)before.cases * figure->sums[RELGUARD_NEW].total;
    uint64_t rest = product % before.total * factor;
    uint64_t hundredths = product / before.total * factor + rest / before.total;
    bool whole = rest % before.total == 0 && hundredths % RELGUARD_HUNDRED == 0;
    return hundredths / RELGUARD_HUNDRED + (over || !whole ? 1u : 0u);
}

uint64_t relguard_share_reaches(const relguard_figure *figure, uint32_t factor) {
    return cases_at(figure, factor, false);
}

static uint64_t least_from(const relguard *guard, const relguard_figure *figure) {
    uint64_t from = cases_at(figure, figure->factor, figure->named);
    return from > guard->rule.worse_cases ? from : guard->rule.worse_cases;
}

bool relguard_figure_stops(const relguard *guard, const relguard_figure *figure) {
    uint64_t cases = figure->sums[RELGUARD_NEW].cases;
    if (relguard_smaller_total(figure) < figure->least_total) return false;
    return cases >= least_from(guard, figure) && relguard_beyond_chance(figure, cases, guard->rule.worse_apart);
}

uint64_t relguard_stops_from(const relguard *guard, const relguard_figure *figure) {
    uint64_t low = least_from(guard, figure);
    uint64_t high = figure->sums[RELGUARD_NEW].cases;
    while (low < high) {
        uint64_t middle = low + (high - low) / SEARCH_HALVES;
        if (relguard_beyond_chance(figure, middle, guard->rule.worse_apart)) high = middle;
        else low = middle + 1u;
    }
    return low;
}
