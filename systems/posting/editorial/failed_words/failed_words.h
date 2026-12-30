#ifndef SYSTEMS_POSTING_EDITORIAL_FAILED_WORDS_FAILED_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_FAILED_WORDS_FAILED_WORDS_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

typedef struct failed_words_case {
    core_str_t told;
    uint16_t http_status;
    uint8_t actor;
    uint8_t held_why;
    uint8_t reserved[4];
} failed_words_case;

typedef enum failed_words_way {
    FAILED_WORDS_OTHER_WAY = 0,
    FAILED_WORDS_SEND_AGAIN = 1,
    FAILED_WORDS_SEND_AGAIN_ONLINE = 2
} failed_words_way;

void failed_words_why(posting_view_buf *buf, const failed_words_case *item);
void failed_words_put_show(posting_view_buf *buf, const failed_words_case *item, const lost_words_step *step);
__attribute__((warn_unused_result)) lost_words_step failed_words_next(const posting_content_state *content,
                                                                      const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state);
__attribute__((warn_unused_result)) lost_words_step failed_words_next_shown(const posting_content_state *content,
                                                                            const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state);
__attribute__((warn_unused_result)) failed_words_way failed_words_way_of(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                         uint8_t post_state, core_str_t told);

#endif
