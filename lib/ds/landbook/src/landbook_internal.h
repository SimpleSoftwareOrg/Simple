#ifndef LIB_DS_LANDBOOK_SRC_LANDBOOK_INTERNAL_H
#define LIB_DS_LANDBOOK_SRC_LANDBOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landbook/landbook.h"

__attribute__((warn_unused_result)) bool landbook_is_empty(const landbook_row *row);
__attribute__((warn_unused_result)) bool landbook_belongs(const landbook_row *row, const landbook_key *key);
__attribute__((warn_unused_result)) uint32_t landbook_slots(uint32_t capacity);
__attribute__((warn_unused_result)) uint32_t landbook_slot(const landbook_key *key, uint32_t step, uint32_t capacity);

#endif
