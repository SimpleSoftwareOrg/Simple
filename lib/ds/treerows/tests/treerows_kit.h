#ifndef LIB_DS_TREEROWS_TESTS_TREEROWS_KIT_H
#define LIB_DS_TREEROWS_TESTS_TREEROWS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/treerows/treerows.h"

enum { KIT_NAMES = 5, KIT_PATHS = 155, KIT_POOL = 4096 };

typedef struct kit_tree {
    treerows_row rows[KIT_PATHS];
} kit_tree;

typedef struct kit_base {
    treerows_row rows[KIT_PATHS];
    char paths[KIT_POOL];
    treerows_base base;
} kit_base;

__attribute__((warn_unused_result)) core_str_t kit_path(uint32_t number);
__attribute__((warn_unused_result)) treerows_row treerows_kit_row(treerows_mode mode, uint8_t text);
__attribute__((warn_unused_result)) bool kit_same(const treerows_row *left, const treerows_row *right);
__attribute__((warn_unused_result)) bool treerows_kit_add(kit_base *into, core_str_t path, const treerows_row *row);
__attribute__((warn_unused_result)) bool kit_make(const kit_tree *tree, kit_base *into);
__attribute__((warn_unused_result)) bool kit_clashes(const kit_tree *tree, uint32_t number);
__attribute__((warn_unused_result)) bool kit_view_is(const treerows_view *view, const kit_tree *tree);

#endif
