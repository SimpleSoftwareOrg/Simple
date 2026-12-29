#ifndef SYSTEMS_POSTING_EDITORIAL_CHANNEL_SIDE_CHANNEL_SIDE_H
#define SYSTEMS_POSTING_EDITORIAL_CHANNEL_SIDE_CHANNEL_SIDE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef enum channel_side_stay {
    CHANNEL_SIDE_NOT_DUE = 0,
    CHANNEL_SIDE_PACK = 1,
    CHANNEL_SIDE_LATE = 2,
    CHANNEL_SIDE_LATE_BEGUN = 3,
    CHANNEL_SIDE_UNSENT = 4
} channel_side_stay;

typedef struct channel_side_post {
    const uint8_t *post_id;
    uint32_t revision;
    uint8_t channel;
    uint8_t reserved[3];
} channel_side_post;

__attribute__((warn_unused_result)) const posting_book_pub *channel_side_publication_of(const posting_content_state *content, const channel_side_post *post);
__attribute__((warn_unused_result)) channel_side_stay channel_side_stay_of(const posting_book_pub *pub);

void channel_side_put_mode(posting_view_buf *buf, uint8_t said, uint8_t channel);
void channel_side_put_note(posting_view_buf *buf, uint8_t said, uint8_t channel);
void channel_side_put_ahead(posting_view_buf *buf, bool has_place);
void channel_side_put_first(posting_view_buf *buf, bool is_off);
void channel_side_put_due(posting_view_buf *buf, uint32_t due);
void channel_side_put_step(posting_view_buf *buf, channel_side_stay stay, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void channel_side_put_more_going(posting_view_buf *buf, uint32_t left_out);
void channel_side_put_more(posting_view_buf *buf, uint32_t left_out, const char *tool);

#endif
