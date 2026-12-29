#ifndef LIB_FMT_MADEFILES_MADEFILES_H
#define LIB_FMT_MADEFILES_MADEFILES_H

#include <stdint.h>

#include "lib/base/core/str.h"

enum { MADEFILES_LINES = 256, MADEFILES_PATH_MOST = 255, MADEFILES_TARGET_MOST = 255 };

typedef struct madefiles_row {
    core_str_t path;
    core_str_t target;
} madefiles_row;

typedef struct madefiles_table {
    madefiles_row rows[MADEFILES_LINES];
    uint32_t count;
} madefiles_table;

typedef enum {
    MADEFILES_GOOD = 0,
    MADEFILES_TOO_MANY,
    MADEFILES_CUT,
    MADEFILES_NO_TAB,
    MADEFILES_BAD_PATH,
    MADEFILES_BAD_TARGET,
    MADEFILES_TWICE
} madefiles_fault;

typedef struct madefiles_refusal {
    madefiles_fault fault;
    uint32_t line;
} madefiles_refusal;

typedef enum { MADEFILES_NONE = 0, MADEFILES_ALL_MADE, MADEFILES_REAL } madefiles_kind;

typedef struct madefiles_answer {
    madefiles_kind kind;
    core_str_t real;
    core_str_t targets[MADEFILES_LINES];
    uint32_t count;
} madefiles_answer;

__attribute__((warn_unused_result)) madefiles_refusal madefiles_read(core_str_t text, madefiles_table *table);
void madefiles_sort(const madefiles_table *table, const core_str_t *paths, uint32_t count, madefiles_answer *answer);

#endif
