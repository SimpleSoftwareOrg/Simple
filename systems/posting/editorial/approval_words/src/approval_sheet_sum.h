#ifndef SYSTEMS_POSTING_EDITORIAL_APPROVAL_WORDS_SRC_APPROVAL_SHEET_SUM_H
#define SYSTEMS_POSTING_EDITORIAL_APPROVAL_WORDS_SRC_APPROVAL_SHEET_SUM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/approval_words/approval_words.h"

enum { APPROVAL_SHEET_SUM = 12, APPROVAL_SHEET_RULES_AT = 12, APPROVAL_SHEET_PLACE_AT = 16, APPROVAL_SHEET_DAY_AT = 28 };

typedef struct approval_sheet_sum {
    uint8_t bytes[2 * SHA256_BYTES];
    bool is_whole;
} approval_sheet_sum;

void approval_sheet_add(approval_sheet_sum *sum, const void *bytes, size_t len);
void approval_sheet_add_pictures(approval_sheet_sum *sum, const approval_words_post *post);
__attribute__((warn_unused_result)) bool approval_sheet_place(const approval_words_post *post, const posting_content_approval *found,
                                                              uint8_t out[APPROVAL_SHEET_SUM]);

#endif
