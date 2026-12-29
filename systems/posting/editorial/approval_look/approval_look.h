#ifndef SYSTEMS_POSTING_EDITORIAL_APPROVAL_LOOK_APPROVAL_LOOK_H
#define SYSTEMS_POSTING_EDITORIAL_APPROVAL_LOOK_APPROVAL_LOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/text_look/text_look.h"

typedef struct approval_look_sheet {
    core_str_t text;
    text_look_out *room;
    bool all_quiet;
    bool is_apart;
} approval_look_sheet;

typedef struct approval_look_text {
    const text_look_out *found;
    core_str_t text;
    core_str_t own_address;
} approval_look_text;

void approval_look_show(posting_view_buf *buf, const approval_words_post *post, const approval_look_sheet *sheet);
__attribute__((warn_unused_result)) uint32_t approval_look_places(const text_look_out *found);
__attribute__((warn_unused_result)) uint32_t approval_look_lines(const approval_look_text *look);
__attribute__((warn_unused_result)) uint32_t approval_look_line(const approval_look_text *look, uint32_t index, posting_view_buf *buf);

#endif
