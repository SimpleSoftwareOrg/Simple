#include <string.h>

#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

static core_str_t name_of(const posting_content_state *content, const posting_content_post *post) {
    const posting_content_event *event = posting_lines_event(content, post->event_id);
    if (event == NULL || event->has_name == 0u) return (core_str_t){0};
    return (core_str_t){event->name, event->name_len <= sizeof event->name ? event->name_len : sizeof event->name};
}

static uint8_t state_left(const posting_content_state *content, const posting_content_post *post, const posting_sheets_viewer *viewer) {
    uint8_t state;
    if (post->used == 0u || (post->state != EDITORIAL_POST_WITHDRAWN_STATE && post->state != EDITORIAL_POST_REJECTED_STATE)) return POSTING_COLUMNS_STATE_NONE;
    state = posting_sheets_state_left(content, post->post_id, viewer);
    if (state != POSTING_COLUMNS_STATE_STILL_ONLINE && state != POSTING_COLUMNS_STATE_NOT_SURE) return POSTING_COLUMNS_STATE_NONE;
    return state;
}

static posting_book_out left_out_enum(uint8_t out) {
    if (out == POSTING_BOOK_OUT_LEAVING) return POSTING_BOOK_OUT_LEAVING;
    if (out == POSTING_BOOK_OUT_ONLINE) return POSTING_BOOK_OUT_ONLINE;
    return out == POSTING_BOOK_OUT_MAYBE ? POSTING_BOOK_OUT_MAYBE : POSTING_BOOK_OUT_NONE;
}

uint8_t posting_sheets_left_state_of_pub(const posting_content_state *content, const posting_content_pub *pub,
                                         uint8_t out, const posting_sheets_viewer *viewer) {
    const bool unwanted = out == POSTING_BOOK_OUT_ONLINE && pub->deletion >= POSTING_BOOK_DELETION_REFUSED &&
                          pub->deletion != POSTING_BOOK_DELETION_KEPT;
    const posting_book_answer found = {.pub = pub, .out = left_out_enum(out), .is_unwanted = unwanted ? 1u : 0u};
    const uint8_t state = posting_sheets_state_message(&found, content, viewer);
    return state == POSTING_COLUMNS_STATE_STILL_ONLINE || state == POSTING_COLUMNS_STATE_NOT_SURE ? state : POSTING_COLUMNS_STATE_NONE;
}

bool posting_sheets_is_left_post(const uint8_t post_id[EDITORIAL_ID_BYTES], const posting_sheets_viewer *viewer) {
    const posting_content_state *content = viewer == NULL ? NULL : viewer->goes.content;
    const uint32_t slot = content == NULL ? POSTING_CONTENT_POSTS_CAP : posting_book_find_post(content->posts, post_id);
    return slot < POSTING_CONTENT_POSTS_CAP && state_left(content, &content->posts[slot], viewer) != POSTING_COLUMNS_STATE_NONE;
}

void posting_sheets_gather_left(const posting_page_wait_source *source, uint32_t slot,
                                posting_sheets_source *said, posting_columns_waiting *row) {
    const posting_sheets_viewer *viewer = said->viewer;
    const posting_content_state *content = viewer == NULL ? NULL : viewer->goes.content;
    const posting_content_post *post = content == NULL || slot >= POSTING_CONTENT_POSTS_CAP ? NULL : &content->posts[slot];
    core_str_t raw;
    *row = (posting_columns_waiting){0};
    if (post == NULL) return;
    raw = viewer->names == NULL ? (core_str_t){0} : post_names_channel(viewer->names, post->channel);
    *said = (posting_sheets_source){.viewer = viewer, .content = content, .event_id = post->event_id,
                                    .text = {post->text, post->text_bytes}, .base_offset_s = viewer->base_offset_s,
                                    .post_state = post->state, .channel = post->channel};
    row->item = (posting_columns_item){.has_item_id = 1u, .has_post_id = 1u, .state = state_left(content, post, viewer),
                                       .channel = posting_columns_channel_words(raw, post->channel, source->room->channel,
                                                                                source->room->channel_cap),
                                       .title = name_of(content, post)};
    memcpy(row->item.item_id, post->post_id, EDITORIAL_ID_BYTES);
    memcpy(row->item.post_id, post->post_id, EDITORIAL_ID_BYTES);
}
