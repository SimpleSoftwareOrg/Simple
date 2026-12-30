#ifndef LIB_DS_SHFIND_TESTS_SHFIND_GOLDEN_H
#define LIB_DS_SHFIND_TESTS_SHFIND_GOLDEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/treerows/treerows.h"

typedef struct shfind_golden_file {
    const char *path;
    treerows_mode mode;
    size_t length;
    const char *text;
} shfind_golden_file;

typedef struct shfind_golden_row {
    const char *words;
    const char *input;
    bool has_input;
    uint8_t exit_code;
    const char *output;
    const char *errors;
} shfind_golden_row;

extern const shfind_golden_file shfind_golden_files[];
extern const size_t shfind_golden_file_count;
extern const shfind_golden_row shfind_golden_rows[];
extern const size_t shfind_golden_row_count;

#endif
