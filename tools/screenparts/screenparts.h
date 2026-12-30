#ifndef TOOLS_SCREENPARTS_SCREENPARTS_H
#define TOOLS_SCREENPARTS_SCREENPARTS_H

#include <stdbool.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef struct screenparts_input {
    core_str_t basic;
    core_str_t extra;
    core_str_t form;
    core_str_t chart;
    core_str_t selection;
    core_arena_t *arena;
} screenparts_input;

bool screenparts_write(const screenparts_input *input, core_buf_t *source, core_buf_t *fault);

#endif
