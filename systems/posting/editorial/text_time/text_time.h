#ifndef SYSTEMS_POSTING_EDITORIAL_TEXT_TIME_TEXT_TIME_H
#define SYSTEMS_POSTING_EDITORIAL_TEXT_TIME_TEXT_TIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/post/post.h"

typedef struct text_time_move {
    post_local_date before;
    post_local_date after;
} text_time_move;

typedef struct text_time_out {
    char *text;
    size_t cap;
    size_t used;
    uint32_t clocks;
    uint32_t dates;
    bool overflow;
} text_time_out;

__attribute__((warn_unused_result)) bool text_time_new_day(const text_time_move *move);
__attribute__((warn_unused_result)) bool text_time_new_clock(const text_time_move *move);
__attribute__((warn_unused_result)) bool text_time_apply(core_str_t text, const text_time_move *move, text_time_out *out);

#endif
