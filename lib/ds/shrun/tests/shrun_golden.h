#ifndef LIB_DS_SHRUN_TESTS_SHRUN_GOLDEN_H
#define LIB_DS_SHRUN_TESTS_SHRUN_GOLDEN_H

#include <stddef.h>
#include <stdint.h>

typedef struct shrun_golden_file {
    const char *path;
    const char *text;
} shrun_golden_file;

typedef struct shrun_golden_row {
    const char *line;
    uint8_t exit_code;
    const char *output;
    const char *errors;
    const char *changes;
} shrun_golden_row;

extern const shrun_golden_file shrun_golden_files[];
extern const size_t shrun_golden_file_count;
extern const shrun_golden_row shrun_golden_rows[];
extern const size_t shrun_golden_row_count;

#endif
