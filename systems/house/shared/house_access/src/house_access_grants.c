#include "systems/house/shared/house_access/src/house_access_part.h"

static uint32_t grants_read(const house_case_facts *target) {
    if (target->grant_count > HOUSE_GRANTS_MAX) return HOUSE_GRANTS_MAX;
    return target->grant_count;
}

static uint32_t level_of(const house_grant *grant, uint32_t person, int32_t today) {
    if (grant->person != person) return 0;
    if (grant->level != HOUSE_GRANT_VIEW && grant->level != HOUSE_GRANT_CONTRIBUTE) return 0;
    if (grant->ends && today > grant->end_day) return 0;
    return grant->level;
}

uint32_t house_access_grant_level(const house_case_facts *target, uint32_t person, int32_t today) {
    uint32_t best = 0;
    if (target == NULL || target->erased || person == 0) return 0;
    uint32_t count = grants_read(target);
    for (uint32_t index = 0; index < count; index++) {
        uint32_t level = level_of(&target->grants[index], person, today);
        if (level > best) best = level;
    }
    return best;
}

uint32_t house_access_grant_slot(const house_case_facts *target, uint32_t person) {
    if (target == NULL) return HOUSE_GRANTS_MAX;
    uint32_t count = grants_read(target);
    for (uint32_t index = 0; index < count; index++) {
        if (target->grants[index].person == person) return index;
    }
    return count;
}
