#ifndef LIB_DS_SLOTINDEX_TESTS_SLOTINDEX_KIT_H
#define LIB_DS_SLOTINDEX_TESTS_SLOTINDEX_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/slotindex/slotindex.h"

typedef uint32_t (*slotindex_kit_bucket)(const void *rows, uint32_t slot);

void slotindex_kit_fill(slotindex *index, const void *rows, slotindex_kit_bucket bucket_of);
__attribute__((warn_unused_result)) bool slotindex_kit_sound(const slotindex *index, const void *rows, slotindex_kit_bucket bucket_of);

#endif
