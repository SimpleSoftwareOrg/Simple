#ifndef LIB_FMT_TREEPACK_TESTS_TREEPACK_KIT_H
#define LIB_FMT_TREEPACK_TESTS_TREEPACK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/treepack/treepack.h"
#include "lib/sim/simrng/simrng.h"

enum {
    TREEPACK_KIT_ROWS = 72,
    TREEPACK_KIT_PATHS = 1024,
    TREEPACK_KIT_WHOLE_BYTES = 219,
    TREEPACK_KIT_STEP_BYTES = 175
};

typedef struct treepack_kit_tree {
    treerows_row rows[TREEPACK_KIT_ROWS];
    char paths[TREEPACK_KIT_PATHS];
    treerows_base base;
} treepack_kit_tree;

typedef struct treepack_kit_room {
    treerows_row rows[TREEPACK_KIT_ROWS];
    char paths[TREEPACK_KIT_PATHS];
    treepack_room room;
} treepack_kit_room;

void treepack_kit_begin(treepack_kit_tree *tree);
void treepack_kit_room_begin(treepack_kit_room *holder);
__attribute__((warn_unused_result)) bool treepack_kit_put(treepack_kit_tree *tree, const char *path, const treerows_row *spec);
void treepack_kit_old(treepack_kit_tree *tree);
void treepack_kit_new(treepack_kit_tree *tree);
__attribute__((warn_unused_result)) treerows_view treepack_kit_view(const treepack_kit_tree *tree);
__attribute__((warn_unused_result)) bool treepack_kit_same(const treerows_base *left, const treerows_base *right);
__attribute__((warn_unused_result)) bool treepack_kit_zero_base(const treerows_base *base);
void treepack_kit_random(simrng_t *random, treepack_kit_tree *tree);
void treepack_kit_fill_whole(uint8_t out[TREEPACK_KIT_WHOLE_BYTES]);
void treepack_kit_fill_step(uint8_t out[TREEPACK_KIT_STEP_BYTES]);
__attribute__((warn_unused_result)) treerows_row treepack_kit_row(treerows_mode mode, uint64_t size, uint8_t text);

#endif
