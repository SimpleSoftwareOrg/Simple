#ifndef SYSTEMS_POSTING_EDITORIAL_STAND_WORDS_STAND_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_STAND_WORDS_STAND_WORDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/post_step/post_step.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

typedef struct stand_words_step {
    uint8_t row;
    uint8_t when[POST_STEP_FACTS];
    const char *action;
    const char *todo;
    uint8_t sends;
    uint8_t reserved[7];
} stand_words_step;

__attribute__((warn_unused_result)) const stand_words_step *stand_words_rows(size_t *count);
__attribute__((warn_unused_result)) const stand_words_step *stand_words_of(const post_step_facts *facts);
__attribute__((warn_unused_result)) const stand_words_step *stand_words_of_week(const post_step_facts *facts);
__attribute__((warn_unused_result)) const char *stand_words_why(const post_step_facts *facts);
__attribute__((warn_unused_result)) bool stand_words_changes_by_hand(const post_step_facts *facts);
__attribute__((warn_unused_result)) bool stand_words_by_hand(const stand_words_step *step);

#endif
