#ifndef SYSTEMS_POSTING_EDITORIAL_LOST_WORDS_LOST_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_LOST_WORDS_LOST_WORDS_H

#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct lost_words_plan {
    const posting_content_state *content;
    const uint8_t *post_id;
    int64_t approved_start_utc;
    uint8_t stale_reason;
    uint8_t reserved[7];
} lost_words_plan;

void lost_words_why(posting_view_buf *buf, const lost_words_plan *plan);
const char *lost_words_action(uint8_t post_state);
const char *lost_words_do(uint8_t post_state);

#endif
