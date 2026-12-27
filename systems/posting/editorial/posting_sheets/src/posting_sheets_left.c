#include <string.h>

#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

enum { LEFT_ROWS = 5 };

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

static void put_one(rows *builder, const posting_content_post *post, const posting_sheets_viewer *viewer, bool show_channel) {
    char channel[POSTING_COLUMNS_CHANNEL_BYTES];
    const posting_sheets_source source = {.viewer = viewer, .content = viewer->goes.content, .event_id = post->event_id,
                                          .text = {post->text, post->text_bytes}, .base_offset_s = viewer->base_offset_s,
                                          .post_state = post->state, .channel = post->channel};
    posting_columns_waiting row = {.item = {.has_item_id = 1u, .has_post_id = 1u, .state = state_left(viewer->goes.content, post, viewer)}};
    const core_str_t name = viewer->names == NULL ? (core_str_t){0} : post_names_channel(viewer->names, post->channel);
    row.item.channel = posting_columns_channel_words(name, post->channel, channel, sizeof channel);
    row.item.title = name_of(viewer->goes.content, post);
    memcpy(row.item.item_id, post->post_id, EDITORIAL_ID_BYTES);
    memcpy(row.item.post_id, post->post_id, EDITORIAL_ID_BYTES);
    posting_sheets_put_waiting(builder, &row);
    posting_sheets_say_row(builder, POSTING_SHEETS_SHAPE_WAITING, &row, &source);
    posting_sheets_put_channel_line(builder, row.item.channel, show_channel);
}

bool posting_sheets_note_channel(core_str_t name, char room[POSTING_COLUMNS_CHANNEL_BYTES], size_t *len) {
    if (name.len == 0u) return false;
    if (*len == 0u) {
        size_t copy = name.len <= POSTING_COLUMNS_CHANNEL_BYTES ? name.len : POSTING_COLUMNS_CHANNEL_BYTES;
        memcpy(room, name.ptr, copy);
        *len = copy;
        return false;
    }
    return name.len != *len || memcmp(name.ptr, room, *len) != 0;
}

bool posting_sheets_left_channel(const posting_sheets_viewer *viewer, char room[POSTING_COLUMNS_CHANNEL_BYTES], size_t *len) {
    uint32_t count = 0u;
    const posting_content_state *content = viewer == NULL ? NULL : viewer->goes.content;
    for (uint32_t slot = 0u; content != NULL && slot < POSTING_CONTENT_POSTS_CAP && count < LEFT_ROWS; slot++) {
        const posting_content_post *post = &content->posts[slot];
        char channel[POSTING_COLUMNS_CHANNEL_BYTES];
        if (state_left(content, post, viewer) == POSTING_COLUMNS_STATE_NONE) continue;
        count += 1u;
        const core_str_t raw = viewer->names == NULL ? (core_str_t){0} : post_names_channel(viewer->names, post->channel);
        if (posting_sheets_note_channel(posting_columns_channel_words(raw, post->channel, channel, sizeof channel), room, len)) return true;
    }
    return false;
}

bool posting_sheets_is_left_post(const uint8_t post_id[EDITORIAL_ID_BYTES], const posting_sheets_viewer *viewer) {
    const posting_content_state *content = viewer == NULL ? NULL : viewer->goes.content;
    const uint32_t slot = content == NULL ? POSTING_CONTENT_POSTS_CAP : posting_book_find_post(content->posts, post_id);
    return slot < POSTING_CONTENT_POSTS_CAP && state_left(content, &content->posts[slot], viewer) != POSTING_COLUMNS_STATE_NONE;
}

bool posting_sheets_is_left(const posting_columns_item *item, const posting_sheets_viewer *viewer) {
    return item->has_post_id != 0u && posting_sheets_is_left_post(item->post_id, viewer);
}

uint32_t posting_sheets_put_left(rows *builder, const posting_sheets_viewer *viewer, bool show_channel) {
    uint32_t count = 0u;
    const posting_content_state *content = viewer == NULL ? NULL : viewer->goes.content;
    for (uint32_t slot = 0u; content != NULL && slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        if (state_left(content, &content->posts[slot], viewer) == POSTING_COLUMNS_STATE_NONE) continue;
        if (count < LEFT_ROWS) put_one(builder, &content->posts[slot], viewer, show_channel);
        count += 1u;
    }
    return count > LEFT_ROWS ? count - LEFT_ROWS : 0u;
}
