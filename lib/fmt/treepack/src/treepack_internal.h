#ifndef LIB_FMT_TREEPACK_SRC_TREEPACK_INTERNAL_H
#define LIB_FMT_TREEPACK_SRC_TREEPACK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/treepack/treepack.h"

enum {
    TREEPACK_MARK_BYTES = 9,
    TREEPACK_SIZE_BYTES = 8,
    TREEPACK_BYTE_BITS = 8,
    TREEPACK_RESULT_AT = 10,
    TREEPACK_BASE_AT = 42
};

typedef struct treepack_walk {
    core_str_t rest;
    treerows_row row;
    char *last;
    size_t length;
    bool ended;
} treepack_walk;

extern const unsigned char treepack_mark[TREEPACK_MARK_BYTES];

__attribute__((warn_unused_result)) bool treepack_before(core_str_t left, core_str_t right);
__attribute__((warn_unused_result)) bool treepack_same(const treerows_row *left, const treerows_row *right);
__attribute__((warn_unused_result)) treepack_fault treepack_next(treepack_walk *walk);

#endif
