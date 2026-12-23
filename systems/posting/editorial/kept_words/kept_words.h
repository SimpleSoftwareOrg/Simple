#ifndef SYSTEMS_POSTING_EDITORIAL_KEPT_WORDS_KEPT_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_KEPT_WORDS_KEPT_WORDS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct kept_words_case {
    const posting_content_state *content;
    core_str_t text;
    char *room;
    size_t room_cap;
    size_t keep_free;
    int64_t start_before;
    int64_t start_after;
    uint8_t changed;
    uint8_t stale_reason;
    uint8_t reserved[6];
} kept_words_case;

void kept_words_put(posting_view_buf *buf, const kept_words_case *kept);

#endif
