#ifndef LIB_DS_SHWRITE_TESTS_SHWRITE_GIT_H
#define LIB_DS_SHWRITE_TESTS_SHWRITE_GIT_H

#include <stddef.h>

#include "lib/ds/treerows/treerows.h"

typedef struct shwrite_git_file {
    const char *path;
    treerows_mode mode;
    const char *text;
} shwrite_git_file;

typedef struct shwrite_git_row {
    const char *name;
    shwrite_git_file before[4];
    const char *patch;
    shwrite_git_file after[4];
} shwrite_git_row;

extern const shwrite_git_row shwrite_git_rows[];
extern const size_t shwrite_git_row_count;

#endif
