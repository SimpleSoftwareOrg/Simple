#ifndef TOOLS_MACHINEWATCH_TIMERUTIL_H
#define TOOLS_MACHINEWATCH_TIMERUTIL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { TIMERUTIL_STAMP_BYTES = 21 };

typedef struct timerutil_words {
    char *storage;
    size_t cap;
    size_t used;
    core_str_t *items;
    uint32_t max_items;
    uint32_t count;
} timerutil_words;

bool timerutil_split_words(core_str_t line, timerutil_words *out);
bool timerutil_format_utc(int64_t epoch_s, char out[TIMERUTIL_STAMP_BYTES]);
bool timerutil_expand_home(core_str_t path, const char *home, char *out, size_t cap);
bool timerutil_parse_f64(core_str_t text, double *value);
bool timerutil_copy_cstr(core_str_t text, char *out, size_t cap);

#endif
