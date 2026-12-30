#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/bytes.h"
#include "lib/ds/relguard/relguard.h"
#include "lib/ds/relguard/src/relguard_internal.h"

__extension__ typedef unsigned __int128 relguard_wide;

static const uint32_t MOST_TOTAL = UINT32_C(1) << (CORE_BITS_OF_32 - 1);

static uint32_t halvings_for(relguard_sum before, relguard_sum now) {
    return before.total > MOST_TOTAL || now.total > MOST_TOTAL ? 1 : 0;
}

bool relguard_beyond_chance(const relguard_figure *figure, uint64_t cases, uint32_t apart) {
    relguard_sum before = figure->sums[RELGUARD_OLD];
    relguard_sum now = figure->sums[RELGUARD_NEW];
    uint32_t halvings = halvings_for(before, now);
    uint64_t before_total = before.total >> halvings;
    uint64_t now_total = now.total >> halvings;
    uint64_t before_cases = before.cases >> halvings;
    uint64_t now_cases = cases >> halvings;
    uint64_t found = now_cases * before_total;
    uint64_t expected = before_cases * now_total;
    relguard_wide distance = found - expected;
    relguard_wide all_cases = now_cases + before_cases;
    return found > expected && distance * distance > all_cases * apart * (now_total * before_total);
}
