#ifndef SYSTEMS_POSTING_EDITORIAL_CHANNEL_SIDE_CHANNEL_SIDE_H
#define SYSTEMS_POSTING_EDITORIAL_CHANNEL_SIDE_CHANNEL_SIDE_H

#include <stdint.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"

typedef enum channel_side_stay {
    CHANNEL_SIDE_NOT_DUE = 0,
    CHANNEL_SIDE_PACK = 1,
    CHANNEL_SIDE_LATE = 2,
    CHANNEL_SIDE_LATE_BEGUN = 3,
    CHANNEL_SIDE_UNSENT = 4
} channel_side_stay;

void channel_side_put_mode(posting_view_buf *buf, uint8_t said, uint8_t channel);
void channel_side_put_note(posting_view_buf *buf, uint8_t said, uint8_t channel);
void channel_side_put_due(posting_view_buf *buf, uint32_t due);
void channel_side_put_step(posting_view_buf *buf, channel_side_stay stay, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void channel_side_put_more(posting_view_buf *buf, uint32_t left_out, const char *tool);

#endif
