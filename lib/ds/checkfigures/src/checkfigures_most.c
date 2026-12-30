#include <stdint.h>

#include "lib/ds/checkfigures/checkfigures.h"

enum { SEARCH_HALVES = 2 };

enum { ROOT_MOST = 131072, NEVER_SEEN = 3, SPREADS_SQUARED = 4 };

static uint64_t root_above(uint64_t square) {
    uint64_t low = 0;
    uint64_t high = ROOT_MOST;
    while (low < high) {
        uint64_t middle = (low + high) / SEARCH_HALVES;
        if (middle * middle < square) low = middle + 1u;
        else high = middle;
    }
    return low;
}

uint32_t checkfigures_most(const checkfigures_row *row) {
    uint64_t catches = row->catches;
    uint64_t expected = catches + root_above(SPREADS_SQUARED * catches) + NEVER_SEEN;
    uint64_t share;
    if (row->runs == 0) return CHECKFIGURES_NOT_KNOWN;
    share = (expected * CHECKFIGURES_CERTAIN + row->runs - 1u) / row->runs;
    return share < CHECKFIGURES_CERTAIN ? share & UINT32_MAX : CHECKFIGURES_CERTAIN;
}
