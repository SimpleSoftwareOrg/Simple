#ifndef LIB_DS_ITEMUP_TESTS_ITEMUP_WORLD_H
#define LIB_DS_ITEMUP_TESTS_ITEMUP_WORLD_H

#include <stddef.h>
#include <stdint.h>

#include "lib/ds/itemup/itemup.h"

typedef struct itemup_world_counts {
    uint32_t words[ITEMUP_ASKS + 1];
    uint32_t acts[ITEMUP_IS_GONE + 1];
    uint32_t most_items;
} itemup_world_counts;

__attribute__((warn_unused_result)) const char *itemup_world_run(const uint8_t *data, size_t size, itemup_world_counts *counts);

#endif
