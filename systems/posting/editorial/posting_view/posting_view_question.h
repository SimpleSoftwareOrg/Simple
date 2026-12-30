#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_POSTING_VIEW_QUESTION_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_POSTING_VIEW_QUESTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"

enum { POSTING_VIEW_QUESTION_CHANNEL_BYTES = 32, POSTING_VIEW_QUESTION_TEXT_MAX = EDITORIAL_TEXT_MAX };

typedef struct posting_view_question_post {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t shown[EDITORIAL_HASH_BYTES];
    core_str_t rows;
    core_str_t text;
    core_str_t shown_hex;
    core_str_t channel;
    char channel_room[POSTING_VIEW_QUESTION_CHANNEL_BYTES];
    uint8_t channel_number;
    bool can_approve;
    bool is_whole;
    uint8_t reserved[5];
} posting_view_question_post;

__attribute__((warn_unused_result)) bool posting_view_question_of(const posting_view_facts *facts, posting_view_scratch *scratch, core_str_t post,
                                                                  posting_view_question_post *question);
__attribute__((warn_unused_result)) bool posting_view_question_is_whole(uint32_t unread, bool overflow);
void posting_view_question_hex(const uint8_t *bytes, size_t count, char *dest);

#endif
