#ifndef LIB_DS_TREEROWS_SRC_TREEROWS_INTERNAL_H
#define LIB_DS_TREEROWS_SRC_TREEROWS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/treerows/treerows.h"

typedef enum { TREEROWS_BEFORE = -1, TREEROWS_SAME = 0, TREEROWS_BEHIND = 1 } treerows_order;

typedef struct treerows_place {
    uint32_t base;
    uint32_t overlay;
} treerows_place;

__attribute__((warn_unused_result)) treerows_order treerows_compare(core_str_t left, core_str_t right);
__attribute__((warn_unused_result)) core_str_t treerows_path_of(const treerows_base *table, uint32_t index);
__attribute__((warn_unused_result)) uint32_t treerows_seek(const treerows_base *table, core_str_t path);
__attribute__((warn_unused_result)) treerows_base treerows_changes(const treerows_overlay *overlay);
__attribute__((warn_unused_result)) bool treerows_take(const treerows_view *view, treerows_place *place, treerows_entry *entry);
__attribute__((warn_unused_result)) bool treerows_has_below(const treerows_view *view, core_str_t folder);

#endif
