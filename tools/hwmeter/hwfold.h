#ifndef TOOLS_HWMETER_HWFOLD_H
#define TOOLS_HWMETER_HWFOLD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/hwline/hwline.h"

typedef struct hwfold_column {
    uint64_t sum_high;
    uint64_t sum_low;
    uint32_t known_ms;
    int64_t least;
    int64_t most;
} hwfold_column;

typedef struct hwfold {
    int64_t at_ms;
    uint32_t span_ms;
    uint32_t seen;
    uint8_t machine_len;
    char machine[HWLINE_MACHINE_MAX];
    hwfold_column column[HWLINE_VALUES];
} hwfold;

void hwfold_begin(hwfold *fold);
bool hwfold_add(hwfold *fold, const hwline *line);
bool hwfold_line(const hwfold *fold, hwline_fold kind, hwline *out);

#endif
