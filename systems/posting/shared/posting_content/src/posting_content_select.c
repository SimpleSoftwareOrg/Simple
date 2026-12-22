#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

size_t pc_slot_variant_len(const char slot[EDITORIAL_IMAGE_NAME_BYTES]) {
    size_t used = 0;
    while (used < EDITORIAL_IMAGE_NAME_BYTES && slot[used] != 0) used++;
    return used;
}

const calendar_image_row *pc_find_image_by_variant(const posting_content_event *event,
                                                   const char *variant, size_t len) {
    const calendar_image_row *best = NULL;
    uint8_t count = event->images_count <= CALENDAR_IMAGES_MAX ? event->images_count : 0;
    for (uint8_t idx = 0; idx < count; idx++) {
        const calendar_image_row *row = &event->images[idx];
        if (row->var_len != len || memcmp(row->variant, variant, len) != 0) continue;
        if (best == NULL || row->order < best->order) best = row;
    }
    return best;
}

static void fill_images(const posting_content_state *state, const posting_content_post *post,
                        const posting_content_event *event, posting_content_view *dest) {
    uint8_t count = post->image_count <= POSTING_CONTENT_IMAGES_MAX ? post->image_count : 0;
    dest->image_count = count;
    dest->has_image_base = state->has_image_base;
    for (uint8_t idx = 0; idx < count; idx++) {
        const char *slot = post->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
        size_t vlen = pc_slot_variant_len(slot);
        posting_content_image *img = &dest->images[idx];
        const calendar_image_row *row = (event != NULL && event->has_images != 0 && vlen > 0)
                                            ? pc_find_image_by_variant(event, slot, vlen)
                                            : NULL;
        memcpy(&img->variant_len, &vlen, 1);
        if (vlen > 0) memcpy(img->variant, slot, vlen);
        if (row != NULL && pc_url_matches_base(state, row->url, row->url_len)) {
            img->has_url = 1;
            img->url_len = row->url_len;
            memcpy(img->url, row->url, row->url_len);
        }
    }
}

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

static bool route_matches_post(const posting_content_route_entry *route, const posting_content_post *post) {
    uint32_t kind_shift = post->kind <= EDITORIAL_KIND_MAX ? (1u << post->kind) : 0u;
    if (route->used == 0 || route->enabled == 0 || route->channel != post->channel) return false;
    if (route->brand != 0 && route->brand != post->brand) return false;
    if (kind_shift == 0u || ((uint32_t)route->kind_mask & kind_shift) == 0u) return false;
    return memcmp(route->lang, post->lang, EDITORIAL_LANG_BYTES) == 0;
}

static uint8_t post_story_flag(const posting_content_state *state, const posting_content_post *post,
                               uint8_t channel) {
    bool explicit_post = false;
    if (post != NULL) {
        for (uint32_t idx = 0; idx < POSTING_CONTENT_ROUTES_CAP; idx++) {
            if (!route_matches_post(&state->routes[idx], post)) continue;
            if (state->route_story[idx] == 2u) return 1u;
            if (state->route_story[idx] == 1u) explicit_post = true;
        }
    }
    if (explicit_post) return 0u;
    if (channel >= 1u && channel <= POSTING_CONTENT_CHANNELS_CAP && state->channel_story[channel - 1u] == 2u) {
        return 1u;
    }
    return 0u;
}

static void fill_story(const posting_content_state *state, const posting_content_post *post, uint8_t channel,
                       posting_content_view *dest) {
    dest->story = post_story_flag(state, post, channel);
}

uint8_t posting_content_post_story_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                      uint8_t channel) {
    uint32_t slot;
    if (state == NULL || post_id == NULL) return 0u;
    slot = pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT) return 0u;
    return post_story_flag(state, &state->posts[slot], channel);
}

uint8_t posting_content_route_story_of(const posting_content_state *state, uint16_t route_id, uint8_t channel) {
    if (state == NULL || channel < 1u || channel > POSTING_CONTENT_CHANNELS_CAP) return 0u;
    if (route_id >= 1u && route_id <= POSTING_CONTENT_ROUTES_CAP) {
        if (state->route_story[route_id - 1u] == 2u) return 1u;
        if (state->route_story[route_id - 1u] == 1u) return 0u;
    }
    return state->channel_story[channel - 1u] == 2u ? 1u : 0u;
}

const posting_content_route_ids *pc_route_ids_for(const posting_content_state *state, const posting_content_post *post,
                                                  uint8_t channel) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_ROUTES_CAP && post != NULL; idx++) {
        if (state->route_slot_ids[idx].present == 0) continue;
        if (route_matches_post(&state->routes[idx], post)) return &state->route_slot_ids[idx];
    }
    return channel >= 1 && channel <= POSTING_CONTENT_CHANNELS_CAP ? &state->channel_route_ids[channel - 1u] : NULL;
}

static void fill_route_ids(const posting_content_state *state, const posting_content_post *post,
                           uint8_t channel, posting_content_view *dest) {
    const posting_content_route_ids *ids = pc_route_ids_for(state, post, channel);
    if (ids != NULL) dest->route_ids = *ids;
}

static void fill_post_info(const posting_content_state *state, const posting_content_post *post,
                           posting_content_view *dest) {
    posting_content_approval found;
    pc_check_approval(state, post, &found);
    memcpy(dest->post_id, post->post_id, EDITORIAL_ID_BYTES);
    dest->revision = post->revision;
    memcpy(dest->lang, post->lang, EDITORIAL_LANG_BYTES);
    if (post->text_bytes <= EDITORIAL_TEXT_MAX) {
        dest->text = (core_str_t){post->text, post->text_bytes};
    }
    dest->approved = found.send_why == POSTING_APPROVAL_OK ? 1u : 0u;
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

static const posting_content_post *fill_post_section(const posting_content_state *state,
                                                      const posting_content_pub *pub,
                                                      posting_content_view *dest) {
    uint32_t post_slot = pc_find_post(state, pub->post_id);
    const posting_content_post *post;
    const posting_content_event *item = NULL;
    uint32_t event_slot;
    if (post_slot == PC_NO_SLOT || state->posts[post_slot].revision != pub->revision) return NULL;
    post = &state->posts[post_slot];
    event_slot = pc_find_event(state, post->event_id);
    if (event_slot != PC_NO_SLOT) item = &state->events[event_slot];
    fill_post_info(state, post, dest);
    fill_images(state, post, item, dest);
    fill_event_info(state, item, dest);
    return post;
}

bool posting_content_lookup(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                            posting_content_view *dest) {
    uint32_t pub_slot;
    const posting_content_pub *pub;
    const posting_content_post *post;
    if (state == NULL || pub_id == NULL || dest == NULL) return false;
    memset(dest, 0, sizeof *dest);
    pub_slot = pc_find_pub(state, pub_id);
    if (pub_slot == PC_NO_SLOT) return false;
    pub = &state->pubs[pub_slot];
    fill_pub_header(state, pub, dest);
    post = fill_post_section(state, pub, dest);
    fill_route_ids(state, post, pub->channel, dest);
    fill_story(state, post, pub->channel, dest);
    return true;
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

core_str_t pc_route_id_of(const posting_content_route_ids *ids, uint8_t kind) {
    if (ids == NULL || ids->present == 0 || kind == 0) return (core_str_t){NULL, 0};
    for (uint8_t idx = 0; idx < ids->count && idx < POSTING_CONTENT_ROUTE_IDS_MAX; idx++) {
        const posting_content_route_id *entry = &ids->items[idx];
        if (entry->kind == kind && entry->len > 0 && entry->len <= POSTING_CONTENT_ROUTE_ID_BYTES) {
            return (core_str_t){entry->value, entry->len};
        }
    }
    return (core_str_t){NULL, 0};
}

core_str_t posting_content_find_route_id(const posting_content_view *item, uint8_t kind) {
    return item == NULL ? (core_str_t){NULL, 0} : pc_route_id_of(&item->route_ids, kind);
}

bool posting_content_channel_of(const posting_content_state *state, uint8_t channel,
                                posting_content_channel *dest) {
    if (state == NULL || dest == NULL || channel < 1 || channel > POSTING_CONTENT_CHANNELS_CAP) return false;
    *dest = state->channels[channel - 1u];
    return dest->has_desc != 0 || dest->has_set != 0;
}

bool posting_content_route_ids_of(const posting_content_state *state, uint8_t channel,
                                  posting_content_route_ids *dest) {
    if (state == NULL || dest == NULL || channel < 1 || channel > POSTING_CONTENT_CHANNELS_CAP) return false;
    *dest = state->channel_route_ids[channel - 1u];
    return dest->present != 0;
}

static void count_tables(const posting_content_state *state, posting_content_counts *counts) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_POSTS_CAP; idx++) {
        if (state->posts[idx].used != 0) counts->posts_used++;
    }
    for (uint32_t idx = 0; idx < POSTING_CONTENT_PUBS_CAP; idx++) {
        if (state->pubs[idx].used == 0) continue;
        counts->pubs_used++;
        if (state->pubs[idx].is_final != 0) counts->pubs_final++;
    }
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        if (state->events[idx].used != 0) counts->events_used++;
    }
}

posting_content_counts posting_content_counts_of(const posting_content_state *state) {
    posting_content_counts counts;
    memset(&counts, 0, sizeof counts);
    if (state == NULL) return counts;
    count_tables(state, &counts);
    counts.posts_dropped = state->posts_dropped;
    counts.pubs_dropped = state->pubs_dropped;
    counts.events_dropped = state->events_dropped;
    counts.unapplied = state->unapplied;
    return counts;
}

static core_str_t pc_bounded_str(const char *ptr, uint16_t len, uint16_t max_len) {
    if (ptr == NULL || len == 0u || len > max_len) return (core_str_t){NULL, 0u};
    return (core_str_t){ptr, len};
}

static const posting_content_post *pc_find_pub_post(const posting_content_state *state,
                                                    const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t pub_slot = pc_find_pub(state, pub_id);
    uint32_t post_slot;
    const posting_content_post *post;
    if (pub_slot == PC_NO_SLOT) return NULL;
    post_slot = pc_find_post(state, state->pubs[pub_slot].post_id);
    if (post_slot == PC_NO_SLOT) return NULL;
    post = &state->posts[post_slot];
    if (post->revision != state->pubs[pub_slot].revision || post->text_bytes > EDITORIAL_TEXT_MAX) return NULL;
    return post;
}

static void pc_fill_desk_content(const posting_content_event *event, uint8_t use_bg,
                                 posting_content_desk_data *dest) {
    if (event->has_content == 0u) return;
    dest->lineup = pc_bounded_str(event->djs, event->djs_bytes, CALENDAR_DJS_MAX);
    if (use_bg != 0u) {
        dest->short_text = pc_bounded_str(event->short_description_bg, event->short_description_bg_bytes,
                                          CALENDAR_SHORT_DESCRIPTION_BG_MAX);
        dest->dress_code = pc_bounded_str(event->dress_code_bg, event->dress_code_bg_bytes,
                                          CALENDAR_DRESS_CODE_BG_MAX);
        return;
    }
    dest->short_text = pc_bounded_str(event->short_description_en, event->short_description_en_bytes,
                                      CALENDAR_SHORT_DESCRIPTION_EN_MAX);
    dest->dress_code = pc_bounded_str(event->dress_code, event->dress_code_bytes, CALENDAR_DRESS_CODE_MAX);
}

static void pc_fill_desk_times(const posting_content_state *state, const posting_content_event *event,
                               posting_content_desk_data *dest) {
    posting_zone_setting zone = pc_zone_setting(state->has_zone != 0u ? &state->zone : NULL);
    if (event->has_core == 0u) return;
    if (!posting_zone_local_date(&zone, event->start_utc, &dest->start_local)) return;
    dest->has_start_local = 1u;
    if (event->end_utc > event->start_utc && posting_zone_local_date(&zone, event->end_utc, &dest->end_local)) {
        dest->has_end_local = 1u;
    }
}

static void pc_fill_desk_event(const posting_content_state *state, const posting_content_event *event,
                               posting_content_desk_data *dest) {
    if (event == NULL) return;
    if (event->has_name != 0u) dest->title = pc_bounded_str(event->name, event->name_len, CALENDAR_TEXT_MAX);
    pc_fill_desk_content(event, dest->use_bg, dest);
    pc_fill_desk_times(state, event, dest);
    if (event->has_tickets != 0u && event->tickets_count > 0u && event->tickets_count <= CALENDAR_TICKETS_MAX) {
        dest->tickets = event->tickets;
        dest->ticket_count = event->tickets_count;
    }
}

bool posting_content_desk_facts(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                posting_content_desk_data *dest) {
    const posting_content_post *post;
    uint32_t event_slot;
    if (state == NULL || pub_id == NULL || dest == NULL) return false;
    memset(dest, 0, sizeof *dest);
    post = pc_find_pub_post(state, pub_id);
    if (post == NULL) return false;
    dest->post_text = pc_bounded_str(post->text, post->text_bytes, EDITORIAL_TEXT_MAX);
    dest->use_bg = (post->lang[0] == 'b' && post->lang[1] == 'g') ? 1u : 0u;
    event_slot = pc_find_event(state, post->event_id);
    if (event_slot != PC_NO_SLOT) pc_fill_desk_event(state, &state->events[event_slot], dest);
    return true;
}
