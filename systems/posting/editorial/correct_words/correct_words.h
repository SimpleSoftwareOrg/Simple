#ifndef SYSTEMS_POSTING_EDITORIAL_CORRECT_WORDS_CORRECT_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_CORRECT_WORDS_CORRECT_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

typedef enum correct_words_message {
    CORRECT_WORDS_NO_MESSAGE = 0,
    CORRECT_WORDS_CHANGEABLE = 1,
    CORRECT_WORDS_FIXED = 2,
    CORRECT_WORDS_GONE = 3
} correct_words_message;

typedef struct correct_words_case {
    approval_words_post post;
    core_str_t typed;
    correct_words_message message;
} correct_words_case;

__attribute__((warn_unused_result)) bool correct_words_is_draftable(uint8_t post_state);
__attribute__((warn_unused_result)) bool correct_words_edit_is_open(const correct_words_case *item);
void correct_words_why_not(posting_view_buf *buf, const correct_words_case *item);

#endif
