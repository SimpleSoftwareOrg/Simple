#ifndef LIB_DS_COSTBOOK_SRC_COSTBOOK_INTERNAL_H
#define LIB_DS_COSTBOOK_SRC_COSTBOOK_INTERNAL_H

#include <stdint.h>

#include "lib/ds/costbook/costbook.h"

enum { COSTBOOK_EMPTY_ROW = 0, COSTBOOK_KIND_ROW, COSTBOOK_CLASS_ROW };

typedef struct costbook_key {
    uint64_t number;
    uint32_t type;
} costbook_key;

typedef struct costbook_figures {
    uint32_t of[COSTBOOK_ANSWERS];
} costbook_figures;

costbook_figures costbook_figures_of(const demand *job);
uint32_t costbook_slots(uint32_t capacity);
uint32_t costbook_slot(costbook_key key, uint32_t step, uint32_t capacity);
const costbook_row *costbook_find(const costbook_row *rows, uint32_t capacity, costbook_key key);

#endif
