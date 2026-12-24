#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/stagetable/src/stagetable_internal.h"
#include "lib/ds/stagetable/stagetable.h"

uint32_t stagetable_count(const stagetable *table) {
    return table->own.count + table->last.count;
}

const stagetable_row *stagetable_at(const stagetable *table, uint32_t index) {
    return index < table->own.count ? &table->own.rows[index] : &table->last.rows[index - table->own.count];
}

uint32_t stagetable_index(const stagetable *table, stagetable_step stage) {
    uint32_t index = 0;
    while (index < stagetable_count(table) && stagetable_at(table, index)->stage != stage) index++;
    return index;
}

stagetable_step stagetable_target(const stagetable *table, stagetable_step step) {
    return step == STAGETABLE_THE_WORK ? table->work : step;
}

const stagetable_row *stagetable_row_of(const stagetable *table, stagetable_step stage) {
    uint32_t index = stagetable_index(table, stage);
    return index < stagetable_count(table) ? stagetable_at(table, index) : NULL;
}

bool stagetable_is_stage(stagetable_step step) {
    return step > STAGETABLE_NOWHERE && step < STAGETABLE_STAGES;
}

stagetable_step stagetable_next(const stagetable *table, stagetable_step stage, stagetable_answer answer) {
    const stagetable_row *row = stagetable_row_of(table, stage);
    if (row == NULL || answer >= STAGETABLE_ANSWERS) return STAGETABLE_NOWHERE;
    return stagetable_target(table, row->follow[answer]);
}

stagetable_step stagetable_undone(const stagetable *table, stagetable_step stage) {
    const stagetable_row *row = stagetable_row_of(table, stage);
    return row == NULL ? STAGETABLE_NOWHERE : stagetable_target(table, row->undone);
}

uint32_t stagetable_silence(const stagetable *table, stagetable_step stage) {
    const stagetable_row *row = stagetable_row_of(table, stage);
    return row == NULL ? STAGETABLE_WAITS : row->silence_minutes;
}

static bool names(const stagetable_step beside[STAGETABLE_BESIDE_MOST], stagetable_step stage) {
    for (uint32_t index = 0; index < STAGETABLE_BESIDE_MOST; index++) {
        if (beside[index] == stage) return true;
    }
    return false;
}

bool stagetable_may_run(const stagetable *table, stagetable_step open, stagetable_step other, stagetable_says screen) {
    const stagetable_row *row = stagetable_row_of(table, open);
    if (row == NULL || !stagetable_is_stage(other)) return false;
    return names(row->beside, other) || (screen == STAGETABLE_NO && names(row->beside_without_screen, other));
}
