#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/relroute/relroute.h"

static uint64_t mixed(uint64_t value) {
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9u;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBu;
    return value ^ (value >> 31);
}

static bool in_parts(const relroute_share *share, uint64_t customer) {
    return mixed(mixed(share->release) ^ customer) % RELROUTE_WHOLE < share->parts;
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
