#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/may/src/may_internal.h"

bool may_person_listed(const may_person *person) {
    return person != NULL && person->person != 0 && (person->flags & MAY_IS_ACTIVE) != 0;
}

static bool may_right_counts(const may_right *right, uint16_t area, uint8_t level, int64_t now_utc) {
    if (right->area != area || right->level < level || right->level > MAY_CHANGE) return false;
    if (right->until_utc == 0) return true;
    return now_utc > 0 && now_utc < right->until_utc;
}

bool may_person_has(const may_asking *asking, uint16_t area, uint8_t level) {
    const may_person *person = asking->person;
    if (!may_person_listed(person)) return false;
    if ((person->flags & MAY_IS_OWNER) != 0) return true;
    if (person->count > MAY_RIGHTS_MAX) return false;
    for (uint8_t index = 0; index < person->count; index++) {
        if (may_right_counts(&person->rights[index], area, level, asking->now_utc)) return true;
    }
    return false;
}

static bool may_asker_counts(const may_asking *asking) {
    if (asking->door != MAY_DOOR_CLAUDE && asking->door != MAY_DOOR_PAGE) return false;
    if (asking->caller == CALL_CALLER_LOGGED) return asking->door == MAY_DOOR_CLAUDE;
    return asking->caller == CALL_CALLER_PERSON && may_person_listed(asking->person);
}

bool may_holds(const may_areas *areas, const may_asking *asking, uint16_t area, uint8_t level) {
    const may_area *row = may_area_of(areas, area);
    if (row == NULL || asking == NULL) return false;
    if (level != MAY_SEE && level != MAY_CHANGE) return false;
    if (!may_asker_counts(asking)) return false;
    if (row->armed == 0) return asking->door == MAY_DOOR_CLAUDE;
    if (asking->caller == CALL_CALLER_LOGGED) return level == MAY_SEE;
    return may_person_has(asking, area, level);
}
