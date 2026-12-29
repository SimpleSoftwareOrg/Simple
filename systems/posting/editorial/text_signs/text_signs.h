#ifndef SYSTEMS_POSTING_EDITORIAL_TEXT_SIGNS_TEXT_SIGNS_H
#define SYSTEMS_POSTING_EDITORIAL_TEXT_SIGNS_TEXT_SIGNS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

enum { TEXT_SIGNS_QUOTED = 24, TEXT_SIGNS_CHANGED_BYTES = 96 };

typedef struct text_signs_found {
    size_t first_at;
    size_t refused_at;
    uint32_t tabs;
    uint32_t breaks;
    uint32_t refused;
    uint32_t reserved;
} text_signs_found;

__attribute__((warn_unused_result)) text_signs_found text_signs_look(core_str_t text);
__attribute__((warn_unused_result)) bool text_signs_clean(core_str_t *text, char *room, size_t room_bytes);
void text_signs_say_refused(posting_view_buf *buf, core_str_t text, const text_signs_found *found);
void text_signs_say_changed(posting_view_buf *buf, const text_signs_found *found);
void text_signs_put_stored(posting_view_buf *buf, core_str_t text);
void text_signs_say_unseen(posting_view_buf *buf, core_str_t text);

#endif
