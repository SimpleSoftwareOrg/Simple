#ifndef LIB_DS_SHTEXT_TESTS_SHTEXT_GOLDEN_H
#define LIB_DS_SHTEXT_TESTS_SHTEXT_GOLDEN_H

#include <stddef.h>

typedef struct shtext_golden_file {
    const char *path;
    const char *text;
} shtext_golden_file;

typedef struct shtext_golden_row {
    const char *words;
    const char *input;
    const char *output;
} shtext_golden_row;

extern const shtext_golden_file shtext_golden_files[];
extern const size_t shtext_golden_file_count;

extern const shtext_golden_row shtext_golden_rows[];
extern const size_t shtext_golden_row_count;

#endif
