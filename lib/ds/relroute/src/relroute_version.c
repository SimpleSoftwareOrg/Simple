#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/hash.h"
#include "lib/ds/relroute/relroute.h"

static bool in_parts(const relroute_share *share, uint64_t customer) {
    return core_mix64(core_mix64(share->release) ^ customer) % RELROUTE_WHOLE < share->parts;
}

static bool in_property(const relroute_share *share, const relroute_known *known) {
    if (share->value == 0 || share->property >= RELROUTE_PROPERTIES) return false;
    return known->properties[share->property] == share->value;
}

relroute_version relroute_version_of(const relroute_share *share, const relroute_known *known) {
    if (share->all) return RELROUTE_NEW;
    if (known->customer == 0) return RELROUTE_OLD;
    if (known->customer == share->always || in_property(share, known)) return RELROUTE_NEW;
    return in_parts(share, known->customer) ? RELROUTE_NEW : RELROUTE_OLD;
}
