#ifndef SYSTEMS_POSTING_EDITORIAL_YES_SHEET_YES_SHEET_H
#define SYSTEMS_POSTING_EDITORIAL_YES_SHEET_YES_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { YES_SHEET_KEY_YES_WORDS = 6 };

typedef struct yes_sheet_ask {
    const posts_state *posts;
    const posting_content_state *content;
    const uint8_t *post_id;
    bool hides_person;
    uint8_t reserved[7];
} yes_sheet_ask;

extern const rows_table yes_sheet_table;

__attribute__((warn_unused_result)) bool yes_sheet_collect(const yes_sheet_ask *ask, unsigned char *place, uint32_t capacity, uint32_t *bytes);
__attribute__((warn_unused_result)) bool yes_sheet_parse_id(core_str_t text, uint8_t out[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) core_str_t yes_sheet_words_of(core_str_t yes);
__attribute__((warn_unused_result)) bool yes_sheet_moment_of(core_str_t text, int64_t *moment);

#endif
