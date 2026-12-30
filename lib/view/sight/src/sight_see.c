#include <stddef.h>

#include "lib/view/sight/sight.h"

static const sight_row *row_of(const sight_table *table, sight_kind kind) {
    for (uint32_t index = 0; index < table->count; index++) {
        if (table->rows[index].kind == kind) return &table->rows[index];
    }
    return NULL;
}

static bool is_shared(const sight_thing *thing, uint32_t person) {
    for (uint32_t index = 0; index < thing->shared_count; index++) {
        if (thing->shared_with[index] == person) return true;
    }
    return false;
}

static uint32_t by_person(const sight_asker *asker, const sight_thing *thing) {
    uint32_t standing = SIGHT_ALWAYS;
    if (asker->who == SIGHT_AGENT) return standing;
    if (asker->person == 0) return 0;
    if (thing->whose == asker->person) standing |= SIGHT_OWN;
    if (is_shared(thing, asker->person)) standing |= SIGHT_SHARED;
    return standing;
}

static uint32_t by_fact(const sight_thing *thing) {
    uint32_t standing = 0;
    if (thing->of_task) standing |= SIGHT_OF_TASK;
    if (thing->of_project) standing |= SIGHT_OF_PROJECT;
    if (thing->may_use) standing |= SIGHT_MAY_USE;
    if (thing->with_reason) standing |= SIGHT_WITH_REASON;
    return standing;
}

static sight_answer by_cell(const sight_cell *cell, uint32_t standing) {
    if ((cell->whole & standing) != 0) return SIGHT_WHOLE;
    return (cell->shape & standing) != 0 ? SIGHT_WITHOUT_CONTENT : SIGHT_NOT_AT_ALL;
}

sight_answer sight_see(const sight_table *table, const sight_asker *asker, const sight_thing *thing) {
    if (thing == NULL || asker->who < SIGHT_OWNER || asker->who > SIGHT_AGENT) return SIGHT_NOT_AT_ALL;
    const sight_row *row = row_of(table, thing->kind);
    uint32_t standing = by_person(asker, thing);
    if (row == NULL) return SIGHT_NOT_AT_ALL;
    if (standing == 0) return SIGHT_NOT_AT_ALL;
    return by_cell(&row->cells[asker->who - SIGHT_OWNER], standing | by_fact(thing));
}
