#ifndef SYSTEMS_POSTING_EDITORIAL_APPROVAL_WORDS_SRC_APPROVAL_NAMED_H
#define SYSTEMS_POSTING_EDITORIAL_APPROVAL_WORDS_SRC_APPROVAL_NAMED_H

#include <stdbool.h>

#include "systems/posting/editorial/approval_words/src/approval_sheet_sum.h"

__attribute__((warn_unused_result)) bool approval_named_is_off(const approval_words_post *post);
void approval_named_say(posting_view_buf *buf, const approval_words_case *item);
void approval_named_sheet(approval_sheet_sum *sum, const approval_words_post *post);

#endif
