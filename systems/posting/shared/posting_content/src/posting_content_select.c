#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

static void fill_event_offsets(const posting_content_state *state, const posting_content_event *event,
                               posting_content_view *dest) {
    posting_zone_setting setting = pc_zone_setting(&state->zone);
    if (state->has_zone == 0 || !posting_zone_valid(&setting)) return;
    dest->has_offsets = 1;
    dest->start_offset_s = posting_zone_offset_s(&setting, event->start_utc);
    dest->end_offset_s = posting_zone_offset_s(&setting, event->end_utc);
}

static void fill_event_info(const posting_content_state *state, const posting_content_event *event,
                            posting_content_view *dest) {
    if (event == NULL) return;
    dest->has_event = 1;
    memcpy(dest->event_id, event->event_id, CALENDAR_ID_BYTES);
    if (event->has_name != 0 && event->name_len <= CALENDAR_TEXT_MAX) {
        dest->event_title = (core_str_t){event->name, event->name_len};
    }
    if (event->slug_len <= POSTING_CONTENT_SLUG_BYTES) dest->event_slug = (core_str_t){event->slug, event->slug_len};
    if (event->has_core == 0) return;
    dest->has_event_time = 1;
    dest->event_start_utc = event->start_utc;
    dest->event_end_utc = event->end_utc;
    fill_event_offsets(state, event, dest);
}

static void fill_sent_start(const posting_content_state *state, const posting_content_post *post, posting_content_view *dest) {
    posting_zone_setting setting = pc_zone_setting(&state->zone);
    if (dest->has_offsets == 0 || post->state == EDITORIAL_POST_DRAFT) return;
    dest->sent_start_utc = post->event_start_utc;
    dest->sent_offset_s = posting_zone_offset_s(&setting, post->event_start_utc);
}

static void fill_post_info(const posting_content_state *state, const posting_content_post *post, int64_t due_utc,
                           posting_content_view *dest) {
    posting_content_approval found;
    posting_book_send send = {.post_id = post->post_id, .revision = post->revision, .with_answer = 1};
    pc_check_approval(state, post, &found);
    memcpy(dest->post_id, post->post_id, EDITORIAL_ID_BYTES);
    dest->revision = post->revision;
    memcpy(dest->lang, post->lang, EDITORIAL_LANG_BYTES);
    if (post->text_bytes <= EDITORIAL_TEXT_MAX) {
        dest->text = (core_str_t){post->text, post->text_bytes};
    }
    dest->starts_past = pc_past_start(state, post, &found, due_utc) ? 1u : 0u;
    bool held = dest->starts_past != 0 || posting_book_other_send(state->pubs, &send) != NULL;
    dest->approved = found.send_why == POSTING_APPROVAL_OK && !held ? 1u : 0u;
    dest->approved_edit = found.edit_why == POSTING_APPROVAL_OK ? 1u : 0u;
    dest->pictures_why = found.pictures_why;
}

static void fill_pub_header(const posting_content_state *state, const posting_content_pub *pub,
                            posting_content_view *dest) {
    memcpy(dest->pub_id, pub->pub_id, EDITORIAL_ID_BYTES);
    dest->channel = pub->channel;
    dest->mode = pub->mode;
    dest->pub_state = pub->state;
    dest->revision = pub->revision;
    dest->live_picture = pub->has_picture;
    if (pub->remote_id_bytes > 0 && pub->remote_id_bytes <= EDITORIAL_REMOTE_ID_MAX) {
        dest->has_remote_id = 1;
        dest->remote_id = (core_str_t){pub->remote_id, pub->remote_id_bytes};
    }
    if (pub->channel >= 1 && pub->channel <= POSTING_CONTENT_CHANNELS_CAP &&
        state->channels[pub->channel - 1u].has_desc != 0) {
        dest->has_desc = 1;
        dest->desc = state->channels[pub->channel - 1u].desc;
    }
}

static void fill_post_section(const posting_content_state *state, const posting_content_pub *pub, posting_content_view *dest) {
    uint32_t post_slot = posting_book_find_revision(state->posts, pub->post_id, pub->revision);
    const posting_content_post *post;
    const posting_content_event *item = NULL;
    uint32_t event_slot;
    if (post_slot == PC_NO_SLOT) return;
    post = &state->posts[post_slot];
    event_slot = pc_find_event(state, post->event_id);
    if (event_slot != PC_NO_SLOT) item = &state->events[event_slot];
    fill_post_info(state, post, pub->due_utc, dest);
    dest->has_image_base = state->has_image_base;
    pc_fill_images(state, post, dest);
    fill_event_info(state, item, dest);
    fill_sent_start(state, post, dest);
}

bool posting_content_lookup(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                            posting_content_view *dest) {
    uint32_t pub_slot;
    const posting_content_pub *pub;
    if (state == NULL || pub_id == NULL || dest == NULL) return false;
    memset(dest, 0, sizeof *dest);
    pub_slot = pc_find_pub(state, pub_id);
    if (pub_slot == PC_NO_SLOT) return false;
    pub = &state->pubs[pub_slot];
    fill_pub_header(state, pub, dest);
    fill_post_section(state, pub, dest);
    pc_fill_place(state, pub, dest);
    return true;
}

bool posting_content_by_hand(const posting_content_state *state, uint8_t channel) {
    uint8_t mode;
    if (state == NULL || channel < 1 || channel > POSTING_CONTENT_CHANNELS_CAP) return false;
    mode = state->channels[channel - 1u].mode;
    return mode == EDITORIAL_MODE_MANUAL || mode == EDITORIAL_MODE_DESK;
}

bool posting_content_lookup_to_call(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                    posting_content_view *dest) {
    return posting_content_lookup(state, pub_id, dest) && !posting_content_by_hand(state, dest->channel);
}

bool posting_content_post_hash(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                               uint32_t revision, uint8_t out_hash[EDITORIAL_HASH_BYTES]) {
    uint32_t post_slot;
    const posting_content_post *post;
    if (state == NULL || post_id == NULL || out_hash == NULL) return false;
    post_slot = pc_find_post(state, post_id);
    if (post_slot == PC_NO_SLOT) return false;
    post = &state->posts[post_slot];
    if (post->has_approval == 0 || post->revision != revision) return false;
    memcpy(out_hash, post->approved_hash, EDITORIAL_HASH_BYTES);
    return true;
}

bool posting_content_channel_of(const posting_content_state *state, uint8_t channel,
                                posting_content_channel *dest) {
    if (state == NULL || dest == NULL || channel < 1 || channel > POSTING_CONTENT_CHANNELS_CAP) return false;
    *dest = state->channels[channel - 1u];
    return dest->has_desc != 0 || dest->has_set != 0;
}

posting_content_counts posting_content_counts_of(const posting_content_state *state) {
    posting_content_counts counts = {0};
    posting_book_counts rows;
    if (state == NULL) return counts;
    rows = posting_book_count(state->posts, state->pubs);
    counts.posts_used = rows.posts_used;
    counts.pubs_used = rows.pubs_used;
    counts.pubs_final = rows.pubs_final;
    counts.events_used = posting_event_book_count(state->events);
    counts.posts_dropped = state->posts_dropped;
    counts.pubs_dropped = state->pubs_dropped;
    counts.events_dropped = state->events_dropped;
    counts.unapplied = state->unapplied;
    return counts;
}
