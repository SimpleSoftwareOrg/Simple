#ifndef LIB_DS_STAGETABLE_SRC_STAGETABLE_INTERNAL_H
#define LIB_DS_STAGETABLE_SRC_STAGETABLE_INTERNAL_H

#include <stdint.h>

#include "lib/ds/stagetable/stagetable.h"

extern const stagetable stagetable_full;
extern const stagetable stagetable_small;
extern const stagetable stagetable_part;
extern const stagetable stagetable_incident;
extern const stagetable stagetable_investigation;
extern const stagetable stagetable_goal;
extern const stagetable stagetable_held_test;

__attribute__((warn_unused_result)) uint32_t stagetable_count(const stagetable *table);
__attribute__((warn_unused_result)) const stagetable_row *stagetable_at(const stagetable *table, uint32_t index);
__attribute__((warn_unused_result)) uint32_t stagetable_index(const stagetable *table, stagetable_step stage);
__attribute__((warn_unused_result)) stagetable_step stagetable_target(const stagetable *table, stagetable_step step);

#endif
