#ifndef SYSTEMS_POSTING_EDITORIAL_FAILED_WORDS_FAILED_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_FAILED_WORDS_FAILED_WORDS_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

typedef struct failed_words_case {
    core_str_t told;
    uint16_t http_status;
    uint8_t actor;
    uint8_t reserved[5];
} failed_words_case;

void failed_words_why(posting_view_buf *buf, const failed_words_case *item);
const char *failed_words_action(uint8_t post_state);
const char *failed_words_do(uint8_t post_state);

#endif
