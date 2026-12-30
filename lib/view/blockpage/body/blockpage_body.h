#ifndef LIB_VIEW_BLOCKPAGE_BODY_BLOCKPAGE_BODY_H
#define LIB_VIEW_BLOCKPAGE_BODY_BLOCKPAGE_BODY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/screenframe/screenframe.h"

typedef struct blockpage_body_in {
    core_str_t parts;
    core_str_t data;
    bool foot;
    uint8_t reserved[7];
} blockpage_body_in;

typedef struct blockpage_body_out {
    core_arena_t *arena;
    core_buf_t *parts;
    core_buf_t *data;
    const core_buf_t *kept_data;
    const char *data_bytes;
    screenframe_member *members;
    uint32_t member_count;
    uint32_t members_max;
    size_t name_max;
    bool full;
    uint8_t reserved[7];
} blockpage_body_out;

__attribute__((warn_unused_result)) bool blockpage_body_check(const blockpage_body_in *body, blockpage_body_out *out);

#endif
