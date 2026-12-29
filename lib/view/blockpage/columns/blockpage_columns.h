#ifndef LIB_VIEW_BLOCKPAGE_COLUMNS_BLOCKPAGE_COLUMNS_H
#define LIB_VIEW_BLOCKPAGE_COLUMNS_BLOCKPAGE_COLUMNS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { BLOCKPAGE_COLUMNS_BLOCKS = 12 };

typedef struct blockpage_columns {
    core_str_t keys[BLOCKPAGE_COLUMNS_BLOCKS];
    uint32_t count;
    uint32_t beside;
    uint32_t aside;
    uint32_t empty;
    bool asked;
    uint8_t reserved[7];
} blockpage_columns;

__attribute__((warn_unused_result)) bool blockpage_columns_two(const blockpage_columns *columns);
__attribute__((warn_unused_result)) bool blockpage_columns_thirds(const blockpage_columns *columns);
void blockpage_columns_names(core_buf_t *out, const blockpage_columns *columns);
void blockpage_columns_parts(core_buf_t *out, const blockpage_columns *columns);

#endif
