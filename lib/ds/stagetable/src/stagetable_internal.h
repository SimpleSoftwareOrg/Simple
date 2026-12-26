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

uint32_t stagetable_count(const stagetable *table);
const stagetable_row *stagetable_at(const stagetable *table, uint32_t index);
uint32_t stagetable_index(const stagetable *table, stagetable_step stage);
stagetable_step stagetable_target(const stagetable *table, stagetable_step step);

#endif
