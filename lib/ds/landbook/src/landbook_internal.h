#ifndef LIB_DS_LANDBOOK_SRC_LANDBOOK_INTERNAL_H
#define LIB_DS_LANDBOOK_SRC_LANDBOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landbook/landbook.h"

bool landbook_is_empty(const landbook_row *row);
bool landbook_belongs(const landbook_row *row, const landbook_key *key);
uint32_t landbook_slots(uint32_t capacity);
uint32_t landbook_slot(const landbook_key *key, uint32_t step, uint32_t capacity);

#endif
