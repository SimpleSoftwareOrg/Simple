#ifndef LIB_DS_CHECKFIGURES_SRC_CHECKFIGURES_INTERNAL_H
#define LIB_DS_CHECKFIGURES_SRC_CHECKFIGURES_INTERNAL_H

#include <stdint.h>

#include "lib/ds/checkfigures/checkfigures.h"

enum { CHECKFIGURES_NONE = CHECKFIGURES_ROWS_MOST };

uint32_t checkfigures_slot(const checkfigures_row *rows, uint32_t capacity, uint64_t check, uint32_t corner);
uint32_t checkfigures_slot_or_new(checkfigures_row *rows, uint32_t capacity, uint64_t check, uint32_t corner);

#endif
