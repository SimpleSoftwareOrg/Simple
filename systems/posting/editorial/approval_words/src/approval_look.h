#ifndef SYSTEMS_POSTING_EDITORIAL_APPROVAL_WORDS_SRC_APPROVAL_LOOK_H
#define SYSTEMS_POSTING_EDITORIAL_APPROVAL_WORDS_SRC_APPROVAL_LOOK_H

#include "systems/posting/editorial/approval_words/approval_words.h"

bool approval_words_show_top(posting_view_buf *buf, const approval_words_post *post, core_str_t text);
void approval_words_show_rest(posting_view_buf *buf, const approval_words_post *post);

#endif
