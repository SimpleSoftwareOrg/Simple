#ifndef LIB_VIEW_BLOCKPAGE_STRIP_BLOCKPAGE_STRIP_H
#define LIB_VIEW_BLOCKPAGE_STRIP_BLOCKPAGE_STRIP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { BLOCKPAGE_STRIP_WAYS = 4 };

typedef enum { BLOCKPAGE_UNMARKED = 0, BLOCKPAGE_CHANGED, BLOCKPAGE_MOVED, BLOCKPAGE_NEW } blockpage_mark;

typedef struct blockpage_strip_way {
    core_str_t address;
    core_str_t title;
} blockpage_strip_way;

typedef struct blockpage_strip {
    const core_str_t *lines;
    core_str_t reason;
    core_str_t says;
    core_str_t warns;
    core_str_t before;
    core_str_t after;
    core_str_t number;
    blockpage_strip_way ways[BLOCKPAGE_STRIP_WAYS];
    uint32_t way_count;
    uint32_t line_count;
    uint32_t changes;
    bool shows_before;
    bool may_drop;
    bool may_keep;
    uint8_t reserved;
} blockpage_strip;

void blockpage_strip_parts(core_buf_t *out, const blockpage_strip *strip, uint32_t wide);
void blockpage_strip_rows(core_buf_t *out, const blockpage_strip *strip);
__attribute__((warn_unused_result)) const char *blockpage_mark_words(uint8_t mark);
__attribute__((warn_unused_result)) const char *blockpage_mark_tail(uint8_t mark);

#endif
