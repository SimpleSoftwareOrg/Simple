#ifndef LIB_VIEW_BLOCKPAGE_HEAD_BLOCKPAGE_HEAD_LINE_H
#define LIB_VIEW_BLOCKPAGE_HEAD_BLOCKPAGE_HEAD_LINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef struct blockpage_head_line {
    core_str_t back_address;
    core_str_t back_says;
    size_t title_bytes;
    bool dated;
    uint8_t reserved[7];
} blockpage_head_line;

void blockpage_head_line_parts(core_buf_t *out, core_buf_t *words, const blockpage_head_line *line);

#endif
