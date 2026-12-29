#ifndef SYSTEMS_POSTING_EDITORIAL_TEXT_DATES_TEXT_DATES_H
#define SYSTEMS_POSTING_EDITORIAL_TEXT_DATES_TEXT_DATES_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { TEXT_DATES_MOST = 8 };

typedef struct text_dates_ask {
    core_str_t text;
    int32_t near_day;
    uint8_t reserved[4];
} text_dates_ask;

typedef struct text_dates_hit {
    size_t offset;
    size_t length;
    int32_t local_day;
    uint8_t reserved[4];
} text_dates_hit;

typedef struct text_dates_out {
    text_dates_hit finds[TEXT_DATES_MOST];
    uint64_t looks;
    uint32_t count;
    uint8_t is_cut;
    uint8_t reserved[3];
} text_dates_out;

void text_dates_find(const text_dates_ask *ask, text_dates_out *out);

#endif
