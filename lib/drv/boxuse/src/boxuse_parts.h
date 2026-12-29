#ifndef LIB_DRV_BOXUSE_SRC_BOXUSE_PARTS_H
#define LIB_DRV_BOXUSE_SRC_BOXUSE_PARTS_H

#include "lib/drv/boxuse/boxuse.h"

__attribute__((warn_unused_result)) boxuse_amount boxuse_added(boxuse_amount sum, boxuse_amount more);
__attribute__((warn_unused_result)) boxuse_amount boxuse_grown(boxuse_amount before, boxuse_amount after);
__attribute__((warn_unused_result)) bool boxuse_read(boxuse *use, const char *file, core_str_t *text);
void boxuse_count(boxuse *use, boxuse_counts *counts);
__attribute__((warn_unused_result)) boxuse_amount boxuse_highest_memory(boxuse *use);
__attribute__((warn_unused_result)) boxuse_amount boxuse_memory_at_rest(const boxuse *use);

#endif
