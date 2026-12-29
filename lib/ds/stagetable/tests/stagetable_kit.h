#ifndef LIB_DS_STAGETABLE_TESTS_STAGETABLE_KIT_H
#define LIB_DS_STAGETABLE_TESTS_STAGETABLE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/stagetable/stagetable.h"

enum { STAGETABLE_KIT_YEAR_MINUTES = 525600, STAGETABLE_KIT_ROOM = STAGETABLE_ROWS_MOST + 1 };

typedef struct stagetable_kit_copy {
    stagetable table;
    stagetable_row rows[STAGETABLE_KIT_ROOM];
} stagetable_kit_copy;

__attribute__((warn_unused_result)) uint32_t stagetable_kit_count(const stagetable *table);
__attribute__((warn_unused_result)) const stagetable_row *stagetable_kit_row(const stagetable *table, uint32_t index);
void stagetable_kit_take(stagetable_kit_copy *copy, stagetable_kind kind);
__attribute__((warn_unused_result)) stagetable_row *stagetable_kit_find(stagetable_kit_copy *copy, stagetable_step stage);
__attribute__((warn_unused_result)) bool stagetable_kit_only_through(const stagetable *table, stagetable_step target, stagetable_step gate);
__attribute__((warn_unused_result)) stagetable_step stagetable_kit_wait(const stagetable *table, stagetable_step stage, uint32_t minutes);
__attribute__((warn_unused_result)) bool stagetable_kit_walk_ends(const stagetable *table, uint32_t steps);

#endif
