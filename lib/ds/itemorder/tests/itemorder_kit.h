#ifndef LIB_DS_ITEMORDER_TESTS_ITEMORDER_KIT_H
#define LIB_DS_ITEMORDER_TESTS_ITEMORDER_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/itemorder/itemorder.h"

enum { ITEMORDER_KIT_ROWS_MOST = 4096 };

itemorder_row itemorder_kit_row(uint64_t number);
itemorder_row itemorder_kit_part(uint64_t number);
uint64_t itemorder_kit_next(const itemorder_row *rows, uint32_t count, const bool *taken);
uint32_t itemorder_kit_all(const itemorder_row *rows, uint32_t count, uint64_t *numbers);

#endif
