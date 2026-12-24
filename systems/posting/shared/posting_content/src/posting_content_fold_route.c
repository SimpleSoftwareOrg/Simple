#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

static posting_route_row row_of(const editorial_route_set *event) {
    return (posting_route_row){.lead_s = event->lead_s, .route_id = event->route_id, .channel = event->channel,
                               .brand = event->brand, .kind_mask = event->kind_mask, .enabled = event->enabled,
                               .lang = {event->lang[0], event->lang[1]}, .flags = event->flags, .used = 1};
}

void posting_content_book_on_rset(void *raw, const ev_head *head, const editorial_route_set *event) {
    posting_content_state *state = raw;
    uint8_t old_channel;
    posting_event_times_see(&state->times, head->time_us);
    if (event->route_id < 1 || event->route_id > EDITORIAL_ROUTES_MAX ||
        event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX ||
        event->enabled > 1 || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    old_channel = state->places.routes[event->route_id - 1u].channel;
    state->places.routes[event->route_id - 1u] = row_of(event);
    pc_note_changes(state, head->time_us);
    pc_keep_hashes_of_channel(state, event->channel);
    if (old_channel != event->channel) pc_keep_hashes_of_channel(state, old_channel);
}

static bool read_route_ids(const editorial_route_ids_set *event, ev_bytes tail, posting_content_route_ids *dest) {
    posting_route_ids_input input = {.bytes = tail.bytes, .len = tail.len, .count = event->id_count,
                                     .lens = {event->len_0, event->len_1, event->len_2, event->len_3}};
    memcpy(input.kinds, event->kinds, sizeof input.kinds);
    if (!posting_route_read_ids(&input, dest)) return false;
    dest->channel = event->channel;
    dest->route_id = event->route_id;
    return true;
}

void posting_content_book_on_rids(void *raw, const ev_head *head, const editorial_route_ids_set *event,
                                  ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_route_ids parsed;
    if (!pc_all_zero(event->reserved, sizeof event->reserved) || !read_route_ids(event, tail, &parsed) ||
        !posting_route_take_ids(&state->places, &parsed)) {
        pc_bump_unapplied(state);
        return;
    }
    pc_note_changes(state, head->time_us);
    pc_keep_hashes_of_channel(state, parsed.channel);
    if (parsed.route_id != 0) pc_keep_hashes_of_channel(state, state->places.routes[parsed.route_id - 1u].channel);
}

void posting_content_book_on_rstory(void *raw, const ev_head *head, const editorial_route_story_set *event) {
    posting_content_state *state = raw;
    if (event == NULL || !pc_all_zero(event->reserved, sizeof event->reserved) ||
        !posting_route_take_story(&state->places, event->route_id, event->channel, event->story)) {
        pc_bump_unapplied(state);
        return;
    }
    pc_note_changes(state, head->time_us);
}

void posting_content_book_on_account(void *raw, const ev_head *head, const editorial_channel_account *event) {
    posting_content_state *state = raw;
    if (!pc_all_zero(event->reserved, sizeof event->reserved) ||
        !posting_route_take_account(&state->places, event->channel, event->account)) {
        pc_bump_unapplied(state);
        return;
    }
    pc_note_changes(state, head->time_us);
}

void posting_content_book_on_rform(void *raw, const ev_head *head, const editorial_route_form_set *event) {
    posting_content_state *state = raw;
    posting_route_form form;
    (void)head;
    memcpy(&form, event, sizeof form);
    if (!editorial_route_form_valid(event) || !posting_route_take_form(&state->places, &form)) pc_bump_unapplied(state);
}

static bool take_prefix(posting_content_state *state, const editorial_image_form_set *event, ev_bytes tail) {
    const void *bytes = tail.bytes;
    core_str_t prefix = {bytes, tail.len};
    if (event->prefix_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) return false;
    return editorial_image_prefix_valid(prefix.ptr, prefix.len) && posting_route_take_prefix(&state->places, event->channel, prefix);
}

void posting_content_book_on_iform(void *raw, const ev_head *head, const editorial_image_form_set *event, ev_bytes tail) {
    posting_content_state *state = raw;
    (void)head;
    if (!take_prefix(state, event, tail)) pc_bump_unapplied(state);
}
