#ifndef SYSTEMS_POSTING_SHARED_POSTING_CONTENT_DESK_POSTING_CONTENT_DESK_H
#define SYSTEMS_POSTING_SHARED_POSTING_CONTENT_DESK_POSTING_CONTENT_DESK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/post/post.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct posting_content_desk_data {
    core_str_t post_text;
    core_str_t title;
    core_str_t short_text;
    core_str_t lineup;
    core_str_t dress_code;
    const posting_event_ticket *tickets;
    uint8_t ticket_count;
    uint8_t use_bg;
    uint8_t has_start_local;
    uint8_t has_end_local;
    uint8_t reserved[4];
    post_local_date start_local;
    post_local_date end_local;
} posting_content_desk_data;

bool posting_content_desk_facts(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                posting_content_desk_data *out);

/* The calendar fields a desk plan of this event carries, in the Bulgarian or the English reading; the post text and nothing of a
 * publication. false when the event is not held. */
bool posting_content_desk_event_facts(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES], uint8_t use_bg,
                                      posting_content_desk_data *out);

#endif
