#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/usage/against/src/usage_against_parts.h"

static const uint64_t tokens_most = UINT64_C(10000000000000);

bool usage_against_has(const usage_against_side *side, uint32_t kind) {
    return (side->known & (1u << kind)) != 0;
}

bool usage_against_add(usage_against_side *side, uint32_t kind, uint64_t number) {
    if (number > tokens_most - side->tokens[kind]) return false;
    side->tokens[kind] += number;
    side->known |= 1u << kind;
    return true;
}

bool usage_against_ppm(uint64_t ours, uint64_t theirs, uint64_t *ppm) {
    uint64_t gap = ours > theirs ? ours - theirs : theirs - ours;
    *ppm = 0;
    if (gap == 0) return true;
    if (theirs == 0) return false;
    *ppm = (gap * USAGE_WHOLE_PPM + theirs - 1) / theirs;
    return true;
}

usage_against_word usage_against_judge(const usage_against_group *group, uint32_t kind) {
    uint64_t ppm = 0;
    if (!usage_against_has(&group->theirs, kind)) return USAGE_AGAINST_NO_TOTAL;
    if (!usage_against_has(&group->ours, kind)) return USAGE_AGAINST_NOT_COUNTED;
    if (!usage_against_ppm(group->ours.tokens[kind], group->theirs.tokens[kind], &ppm)) return USAGE_AGAINST_DIFFERS;
    return ppm <= USAGE_AGAINST_FITS_PPM ? USAGE_AGAINST_FITS : USAGE_AGAINST_DIFFERS;
}
