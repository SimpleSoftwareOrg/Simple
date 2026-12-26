#ifndef LIB_DS_SHREAD_TESTS_SHREAD_GOLDEN_H
#define LIB_DS_SHREAD_TESTS_SHREAD_GOLDEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/treerows/treerows.h"

typedef struct shread_golden_file {
    const char *path;
    treerows_mode mode;
    const char *text;
} shread_golden_file;

typedef struct shread_golden_row {
    const char *words;
    const char *input;
    bool input_is_file;
    uint8_t exit_code;
    const char *output;
    const char *errors;
} shread_golden_row;

extern const shread_golden_file shread_golden_files[];
extern const size_t shread_golden_file_count;
extern const shread_golden_row shread_golden_rows[];
extern const size_t shread_golden_row_count;

#endif
