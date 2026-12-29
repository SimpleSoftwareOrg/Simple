#ifndef LIB_DRV_TREEPUT_TESTS_TREEPUT_KIT_H
#define LIB_DRV_TREEPUT_TESTS_TREEPUT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/treeput/treeput.h"
#include "lib/sim/simrng/simrng.h"

enum { TREEPUTKIT_NAMES = 4, TREEPUTKIT_PATHS = 84, TREEPUTKIT_POOL = 2048, TREEPUTKIT_TEXTS = 64, TREEPUTKIT_TEXT_ROOM = 512 };

typedef struct treeputkit_tree {
    treerows_row rows[TREEPUTKIT_PATHS];
} treeputkit_tree;

typedef struct treeputkit_version {
    treerows_row rows[TREEPUTKIT_PATHS];
    char paths[TREEPUTKIT_POOL];
    treerows_view view;
} treeputkit_version;

__attribute__((warn_unused_result)) core_str_t treeputkit_path(uint32_t number);
__attribute__((warn_unused_result)) uint32_t treeputkit_number(core_str_t path);
__attribute__((warn_unused_result)) treerows_row treeputkit_row(treerows_mode mode, uint8_t text);
__attribute__((warn_unused_result)) bool treeputkit_same(const treerows_row *left, const treerows_row *right);
__attribute__((warn_unused_result)) bool treeputkit_bytes(void *context, const treerows_row *row, core_str_t *bytes);
__attribute__((warn_unused_result)) bool treeputkit_is_folder(const treeputkit_tree *tree, uint32_t number);
__attribute__((warn_unused_result)) uint32_t treeputkit_entries(const treeputkit_tree *tree);
__attribute__((warn_unused_result)) bool treeputkit_set(treeputkit_tree *tree, uint32_t number, const treerows_row *row);
__attribute__((warn_unused_result)) bool treeputkit_put(treeputkit_tree *tree, const char *path, treerows_mode mode, uint8_t text);
void treeputkit_change(treeputkit_tree *tree, simrng_t *random, uint32_t count);
void treeputkit_make(const treeputkit_tree *tree, treeputkit_version *version);

#endif
