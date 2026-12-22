#ifndef SYSTEMS_FACTORY_WORK_RUN_PATCH_PAGE_PATCH_PAGE_H
#define SYSTEMS_FACTORY_WORK_RUN_PATCH_PAGE_PATCH_PAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { PATCH_PAGE_WIDTH_MIN = 24, PATCH_PAGE_LINES_MAX = 6 };

typedef struct patch_page_ask {
    uint32_t part;
    uint32_t width;
    uint32_t bytes;
    uint32_t rows;
} patch_page_ask;

typedef struct patch_page {
    uint32_t parts;
    uint32_t rows;
    uint32_t marked;
    uint32_t lines[PATCH_PAGE_LINES_MAX];
} patch_page;

patch_page patch_page_write(core_buf_t *into, core_str_t patch, const patch_page_ask *ask);

#endif
