#include <stdint.h>

#include "lib/ds/scorebook/scorebook.h"

enum {
    ROOT_HIGHEST_BIT = 31,
    SCORE_HUNDREDTHS = 196,
    HUNDRED = 100,
    SPREAD_EACH = 400000000,
    SPREAD_ALWAYS = 384160000,
    EACH = 20000,
    MIDDLE_ALWAYS = 38416
};

static uint64_t root_of(uint64_t value) {
    uint64_t root = 0;
    for (uint64_t bit = UINT64_C(1) << ROOT_HIGHEST_BIT; bit > 0; bit >>= 1) {
        uint64_t next = root | bit;
        if (next * next <= value) root = next;
    }
    return root;
}

scorebook_range scorebook_range_of(uint32_t hits, uint32_t of) {
    uint64_t middle = (uint64_t)EACH * hits + MIDDLE_ALWAYS;
    uint64_t whole = (uint64_t)EACH * of + MIDDLE_ALWAYS + MIDDLE_ALWAYS;
    uint64_t side;
    if (of == 0 || of > SCOREBOOK_OF_MOST || hits > of) return (scorebook_range){0, SCOREBOOK_WHOLE_PPM};
    side = SCORE_HUNDREDTHS * root_of((uint64_t)SPREAD_EACH * hits * (of - hits) / of + SPREAD_ALWAYS) / HUNDRED;
    uint64_t low = (middle - side) * SCOREBOOK_WHOLE_PPM / whole;
    uint64_t high = ((middle + side) * SCOREBOOK_WHOLE_PPM + whole - 1u) / whole;
    return (scorebook_range){low <= SCOREBOOK_WHOLE_PPM ? low & UINT32_MAX : SCOREBOOK_WHOLE_PPM,
                             high <= SCOREBOOK_WHOLE_PPM ? high & UINT32_MAX : SCOREBOOK_WHOLE_PPM};
}
