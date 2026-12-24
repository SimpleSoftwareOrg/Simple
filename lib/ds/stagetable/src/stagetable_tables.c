#include <stddef.h>
#include <stdint.h>

#include "lib/ds/stagetable/src/stagetable_internal.h"
#include "lib/ds/stagetable/stagetable.h"

const stagetable *stagetable_of(stagetable_kind kind) {
    static const stagetable *const tables[STAGETABLE_KINDS] = {
        [STAGETABLE_FULL] = &stagetable_full,
        [STAGETABLE_SMALL] = &stagetable_small,
        [STAGETABLE_PART] = &stagetable_part,
        [STAGETABLE_INCIDENT] = &stagetable_incident,
        [STAGETABLE_INVESTIGATION] = &stagetable_investigation,
        [STAGETABLE_GOAL] = &stagetable_goal,
        [STAGETABLE_HELD_TEST] = &stagetable_held_test,
    };
    return kind < STAGETABLE_KINDS ? tables[kind] : NULL;
}

stagetable_kind stagetable_pick(const stagetable_facts *facts) {
    const stagetable_says says[] = {facts->event, facts->screen, facts->rights, facts->money, facts->data};
    for (size_t index = 0; index < sizeof says / sizeof says[0]; index++) {
        if (says[index] != STAGETABLE_NO) return STAGETABLE_FULL;
    }
    return STAGETABLE_SMALL;
}

stagetable_place stagetable_grown(stagetable_place place, const stagetable_facts *facts) {
    const stagetable *table = stagetable_of(place.kind);
    uint32_t index = 0;
    if (table == NULL || table->grows.kind != stagetable_pick(facts)) return place;
    index = stagetable_index(table, place.stage);
    if (index >= table->own.count) return place;
    if (index < stagetable_index(table, table->work)) return (stagetable_place){table->grows.kind, place.stage};
    return table->grows;
}
