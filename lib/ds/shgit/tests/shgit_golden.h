#ifndef LIB_DS_SHGIT_TESTS_SHGIT_GOLDEN_H
#define LIB_DS_SHGIT_TESTS_SHGIT_GOLDEN_H

#include <stddef.h>

#include "lib/ds/treerows/treerows.h"

typedef struct shgit_golden_side {
    treerows_mode mode;
    size_t bytes;
    const char *text;
} shgit_golden_side;

typedef struct shgit_golden_file {
    const char *path;
    shgit_golden_side sides[3];
} shgit_golden_file;

typedef struct shgit_golden_row {
    const char *words;
    const char *output;
} shgit_golden_row;

extern const shgit_golden_file shgit_golden_files[];
extern const size_t shgit_golden_file_count;
extern const shgit_golden_row shgit_golden_rows[];
extern const size_t shgit_golden_row_count;

#endif
