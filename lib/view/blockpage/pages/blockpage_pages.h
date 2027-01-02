#ifndef LIB_VIEW_BLOCKPAGE_PAGES_BLOCKPAGE_PAGES_H
#define LIB_VIEW_BLOCKPAGE_PAGES_BLOCKPAGE_PAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { BLOCKPAGE_PAGES_MAX = 15, BLOCKPAGE_PAGES_TITLE_BYTES = 160 };

typedef struct blockpage_pages_item {
    core_str_t address;
    core_str_t title;
    core_str_t says;
    uint32_t badge;
    bool show_says;
    uint8_t reserved[3];
} blockpage_pages_item;

void blockpage_pages_head(core_buf_t *out, uint32_t count);
void blockpage_pages_row(core_buf_t *out, core_buf_t *words, uint32_t index, const blockpage_pages_item *item);

#endif
