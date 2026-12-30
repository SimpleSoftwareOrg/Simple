#ifndef LIB_VIEW_BLOCKPAGE_RENAME_BLOCKPAGE_RENAME_H
#define LIB_VIEW_BLOCKPAGE_RENAME_BLOCKPAGE_RENAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screenweight/screenweight.h"

enum { BLOCKPAGE_RENAME_DEPTH = SCREENWEIGHT_DEPTH_MAX };

typedef struct blockpage_rename_stop {
    const json_value_t *value;
    size_t next;
    bool args;
    uint8_t reserved[7];
} blockpage_rename_stop;

typedef struct blockpage_rename {
    core_buf_t *out;
    core_buf_t *text;
    core_str_t key;
    blockpage_rename_stop stops[BLOCKPAGE_RENAME_DEPTH];
    size_t depth;
    bool broken;
    uint8_t reserved[7];
} blockpage_rename;

void blockpage_rename_path(blockpage_rename *rename, core_str_t path);
__attribute__((warn_unused_result)) bool blockpage_rename_value(blockpage_rename *rename, const json_value_t *value);

#endif
