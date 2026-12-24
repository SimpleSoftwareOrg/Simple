#ifndef TOOLS_HWMETER_HWJUDGE_H
#define TOOLS_HWMETER_HWJUDGE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/hwline/hwline.h"

typedef enum hwtruth_kind { HWTRUTH_CPU = 0, HWTRUTH_MEMORY, HWTRUTH_TMPFS, HWTRUTH_CACHE, HWTRUTH_DISK, HWTRUTH_KINDS } hwtruth_kind;

typedef enum hwtruth_number { HWTRUTH_START_MS = 0, HWTRUTH_FULL_MS, HWTRUTH_END_MS, HWTRUTH_AMOUNT, HWTRUTH_NUMBERS } hwtruth_number;

typedef struct hwtruth {
    hwtruth_kind kind;
    int64_t number[HWTRUTH_NUMBERS];
} hwtruth;

const char *hwtruth_name(hwtruth_kind kind);
bool hwtruth_kind_read(core_str_t text, hwtruth_kind *kind);
bool hwtruth_write(core_buf_t *into, const hwtruth *truth);
bool hwtruth_read(core_str_t text, hwtruth *truth);

typedef enum hwjudge_verdict { HWJUDGE_GOOD = 0, HWJUDGE_OFF, HWJUDGE_MISSING, HWJUDGE_EMPTY } hwjudge_verdict;

typedef struct hwjudge_result {
    hwjudge_verdict verdict;
    int64_t moved;
    int64_t off_mille;
} hwjudge_result;

hwjudge_result hwjudge_step(core_str_t lines, const hwtruth *truth, hwline *line);
bool hwjudge_all(core_str_t lines, core_str_t truths, hwline *line, core_buf_t *rows);

#endif
