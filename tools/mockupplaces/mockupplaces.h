#ifndef TOOLS_MOCKUPPLACES_MOCKUPPLACES_H
#define TOOLS_MOCKUPPLACES_MOCKUPPLACES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { MOCKUPPLACES_CATALOGS = 24 };

typedef struct mockupplaces_input {
    core_str_t common;
    core_str_t extensions;
    core_str_t functions;
    const core_str_t *catalogs;
    core_arena_t *arena;
    uint32_t catalog_count;
    uint8_t reserved[4];
} mockupplaces_input;

bool mockupplaces_write(const mockupplaces_input *input, core_buf_t *source, core_buf_t *fault);

#endif
