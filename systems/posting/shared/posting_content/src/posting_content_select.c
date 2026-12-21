#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

enum {
    HASH_JOIN_BYTES = 69,
    HASH_V2_TAG_BYTES = 9,
    HASH_V2_JOIN_BYTES = 78,
    HASH_IMAGE_ITEM_BYTES = 67
};

static const uint8_t PC_HASH_V2_TAG[HASH_V2_TAG_BYTES] = {
    'P', 'O', 'S', 'T', 'H', 'A', 'S', 'H', 2u
};

bool pc_all_zero(const void *bytes, size_t count) {
    const uint8_t *data = bytes;
    for (size_t idx = 0; idx < count; idx++) {
        if (data[idx] != 0) return false;
    }
    return true;
}

bool pc_valid_lang(const char lang[EDITORIAL_LANG_BYTES]) {
    unsigned char first = 0;
    unsigned char second = 0;
    memcpy(&first, lang, 1);
    memcpy(&second, lang + 1, 1);
    return first >= 'a' && first <= 'z' && second >= 'a' && second <= 'z';
}

bool pc_valid_variant(const char *name, size_t len) {
    if (name == NULL || len == 0 || len > CALENDAR_IMAGE_VARIANT_MAX) return false;
    for (size_t idx = 0; idx < len; idx++) {
        unsigned char byte = 0;
        memcpy(&byte, name + idx, 1);
        bool lower = byte >= 'a' && byte <= 'z';
        bool digit = byte >= '0' && byte <= '9';
        if (!lower && !digit && byte != '-') return false;
    }
    return true;
}

static bool printable_url_chars(const char *url, size_t len) {
    for (size_t idx = 0; idx < len; idx++) {
        unsigned char byte = 0;
        memcpy(&byte, url + idx, 1);
        if (byte < 0x21u || byte > 0x7Eu) return false;
    }
    return true;
}

bool pc_valid_https_url(const char *url, size_t len, size_t max_len) {
    static const char prefix[] = "https://";
    unsigned char first = 0;
    if (url == NULL || len < 9 || len > max_len || memcmp(url, prefix, 8) != 0) return false;
    memcpy(&first, url + 8, 1);
    if (first == '/' || first == '?' || first == '#') return false;
    return printable_url_chars(url, len);
}

bool pc_url_matches_base(const posting_content_state *state, const char *url, size_t url_len) {
    size_t base_len;
    if (state == NULL || state->has_image_base == 0 || state->image_base_bytes == 0) return false;
    if (state->image_base_bytes > POSTING_CONTENT_IMAGE_BASE_MAX) return false;
    base_len = state->image_base_bytes;
    if (!pc_valid_https_url(url, url_len, CALENDAR_IMAGE_URL_MAX) || url_len < base_len) return false;
    if (memcmp(url, state->image_base, base_len) != 0) return false;
    if (state->image_base[base_len - 1u] == '/' || url_len == base_len) return true;
    return url[base_len] == '/';
}

bool pc_content_hash(const posting_content_post *post, uint8_t dest[EDITORIAL_HASH_BYTES]) {
    uint8_t text_digest[SHA256_BYTES];
    uint8_t images_digest[SHA256_BYTES];
    uint8_t joined[HASH_JOIN_BYTES];
    uint8_t raw_len[2];
    if (post == NULL || dest == NULL || post->text_bytes > EDITORIAL_TEXT_MAX ||
        post->image_count > EDITORIAL_IMAGES_MAX) return false;
    if (!sha256_of(post->text, post->text_bytes, text_digest)) return false;
    if (!sha256_of(post->images, (size_t)post->image_count * EDITORIAL_IMAGE_NAME_BYTES, images_digest)) return false;
    memcpy(raw_len, &post->text_bytes, sizeof raw_len);
    memcpy(joined, text_digest, SHA256_BYTES);
    memcpy(joined + SHA256_BYTES, images_digest, SHA256_BYTES);
    joined[64] = post->image_count;
    joined[65] = raw_len[0];
    joined[66] = raw_len[1];
    memcpy(joined + 67, post->lang, EDITORIAL_LANG_BYTES);
    return sha256_of(joined, sizeof joined, dest);
}

static size_t slot_variant_len(const char slot[EDITORIAL_IMAGE_NAME_BYTES]) {
    size_t used = 0;
    while (used < EDITORIAL_IMAGE_NAME_BYTES && slot[used] != 0) used++;
    return used;
}

static const calendar_image_row *find_image_by_variant(const posting_content_event *event,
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
        size_t vlen = slot_variant_len(slot);
        posting_content_image *img = &dest->images[idx];
        const calendar_image_row *row = (event != NULL && event->has_images != 0 && vlen > 0)
                                            ? find_image_by_variant(event, slot, vlen)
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

static void fill_event_info(const posting_content_state *state, const posting_content_event *event,
                            posting_content_view *dest) {
    if (event == NULL) return;
    dest->has_event = 1;
    memcpy(dest->event_id, event->event_id, CALENDAR_ID_BYTES);
    if (event->has_name != 0 && event->name_len <= CALENDAR_TEXT_MAX) {
        dest->event_title = (core_str_t){event->name, event->name_len};
    }
    if (event->has_core == 0) return;
    dest->has_event_time = 1;
    dest->event_start_utc = event->start_utc;
    dest->event_end_utc = event->end_utc;
    if (state->has_zone != 0 && pc_zone_valid(&state->zone)) {
        dest->has_offsets = 1;
        dest->start_offset_s = pc_zone_offset_s(&state->zone, event->start_utc);
        dest->end_offset_s = pc_zone_offset_s(&state->zone, event->end_utc);
    }
}

static bool route_matches_post(const posting_content_route_entry *route, const posting_content_post *post) {
    uint32_t kind_shift = post->kind <= EDITORIAL_KIND_MAX ? (1u << post->kind) : 0u;
    if (route->used == 0 || route->enabled == 0 || route->channel != post->channel) return false;
    if (route->brand != 0 && route->brand != post->brand) return false;
    if (kind_shift == 0u || ((uint32_t)route->kind_mask & kind_shift) == 0u) return false;
    return memcmp(route->lang, post->lang, EDITORIAL_LANG_BYTES) == 0;
}

static bool route_story_matches(const posting_content_route_entry *route, const posting_content_post *post) {
    return route_matches_post(route, post);
}

static uint8_t post_story_flag(const posting_content_state *state, const posting_content_post *post,
                               uint8_t channel) {
    bool explicit_post = false;
    if (post != NULL) {
        for (uint32_t idx = 0; idx < POSTING_CONTENT_ROUTES_CAP; idx++) {
            if (!route_story_matches(&state->routes[idx], post)) continue;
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

static void fill_route_ids(const posting_content_state *state, const posting_content_post *post,
                           uint8_t channel, posting_content_view *dest) {
    if (post != NULL) {
        for (uint32_t idx = 0; idx < POSTING_CONTENT_ROUTES_CAP; idx++) {
            if (!route_matches_post(&state->routes[idx], post)) continue;
            if (state->route_slot_ids[idx].present != 0) {
                dest->route_ids = state->route_slot_ids[idx];
                return;
            }
        }
    }
    if (channel >= 1 && channel <= POSTING_CONTENT_CHANNELS_CAP) {
        dest->route_ids = state->channel_route_ids[channel - 1u];
    }
}

static void pc_put_le16(uint8_t out[2], uint16_t value) {
    uint32_t low = (uint32_t)value & 0xFFu;
    uint32_t high = ((uint32_t)value >> 8) & 0xFFu;
    memcpy(out, &low, 1u);
    memcpy(out + 1u, &high, 1u);
}

static const calendar_image_row *pc_resolved_row(const posting_content_event *event,
                                                 const char *slot, size_t vlen) {
    if (event == NULL || event->has_images == 0 || vlen == 0) return NULL;
    return find_image_by_variant(event, slot, vlen);
}

static bool pc_hash_one_image_v2(const posting_content_post *post, const posting_content_event *event,
                                 uint8_t idx, uint8_t out[SHA256_BYTES]) {
    uint8_t item[HASH_IMAGE_ITEM_BYTES];
    const char *slot = post->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
    size_t vlen = slot_variant_len(slot);
    const calendar_image_row *row = pc_resolved_row(event, slot, vlen);
    uint16_t url_len = (row != NULL && row->url_len <= CALENDAR_IMAGE_URL_MAX) ? row->url_len : 0u;
    uint8_t vbyte = 0;
    if (!sha256_of(slot, vlen, item + 1u)) return false;
    if (!sha256_of(url_len > 0 ? row->url : "", url_len, item + 35u)) return false;
    memcpy(&vbyte, &vlen, sizeof vbyte);
    item[0] = vbyte;
    pc_put_le16(item + 33u, url_len);
    return sha256_of(item, sizeof item, out);
}

static bool pc_hash_images_v2(const posting_content_post *post, const posting_content_event *event,
                              uint8_t out[SHA256_BYTES]) {
    uint8_t count = post->image_count;
    uint8_t pair[SHA256_BYTES * 2u];
    uint8_t item[SHA256_BYTES];
    if (!sha256_of(&count, 1u, out)) return false;
    for (uint8_t idx = 0; idx < count; idx++) {
        if (!pc_hash_one_image_v2(post, event, idx, item)) return false;
        memcpy(pair, out, SHA256_BYTES);
        memcpy(pair + SHA256_BYTES, item, SHA256_BYTES);
        if (!sha256_of(pair, sizeof pair, out)) return false;
    }
    return true;
}

static bool pc_content_hash_v2(const posting_content_post *post, const posting_content_event *event,
                               uint8_t dest[EDITORIAL_HASH_BYTES]) {
    uint8_t joined[HASH_V2_JOIN_BYTES];
    uint8_t raw_len[2];
    if (post == NULL || dest == NULL || post->text_bytes > EDITORIAL_TEXT_MAX ||
        post->image_count > EDITORIAL_IMAGES_MAX) return false;
    if (!sha256_of(post->text, post->text_bytes, joined + 9u)) return false;
    if (!pc_hash_images_v2(post, event, joined + 41u)) return false;
    pc_put_le16(raw_len, post->text_bytes);
    memcpy(joined, PC_HASH_V2_TAG, HASH_V2_TAG_BYTES);
    joined[73] = post->image_count;
    joined[74] = raw_len[0];
    joined[75] = raw_len[1];
    memcpy(joined + 76u, post->lang, EDITORIAL_LANG_BYTES);
    return sha256_of(joined, sizeof joined, dest);
}

static bool pc_post_hash_ok(const posting_content_post *post, const posting_content_event *event) {
    uint8_t digest[EDITORIAL_HASH_BYTES];
    if (pc_content_hash_v2(post, event, digest) &&
        memcmp(digest, post->approved_hash, EDITORIAL_HASH_BYTES) == 0) {
        return true;
    }
    return pc_content_hash(post, digest) &&
           memcmp(digest, post->approved_hash, EDITORIAL_HASH_BYTES) == 0;
}

static void fill_post_info(const posting_content_post *post, const posting_content_event *event,
                           posting_content_view *dest) {
    bool post_live_state = post->state == EDITORIAL_POST_APPROVED_STATE ||
                           post->state == EDITORIAL_POST_SCHEDULED_STATE;
    memcpy(dest->post_id, post->post_id, EDITORIAL_ID_BYTES);
    dest->revision = post->revision;
    memcpy(dest->lang, post->lang, EDITORIAL_LANG_BYTES);
    if (post->text_bytes <= EDITORIAL_TEXT_MAX) {
        dest->text = (core_str_t){post->text, post->text_bytes};
    }
    if (post->has_approval != 0 && post_live_state && pc_post_hash_ok(post, event)) {
        dest->approved = 1;
    }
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
    fill_post_info(post, item, dest);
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

core_str_t posting_content_find_route_id(const posting_content_view *item, uint8_t kind) {
    if (item == NULL || item->route_ids.present == 0 || kind == 0) return (core_str_t){NULL, 0};
    uint8_t count = item->route_ids.count <= POSTING_CONTENT_ROUTE_IDS_MAX
                        ? item->route_ids.count
                        : POSTING_CONTENT_ROUTE_IDS_MAX;
    for (uint8_t idx = 0; idx < count; idx++) {
        const posting_content_route_id *entry = &item->route_ids.items[idx];
        if (entry->kind == kind && entry->len > 0 && entry->len <= POSTING_CONTENT_ROUTE_ID_BYTES) {
            return (core_str_t){entry->value, entry->len};
        }
    }
    return (core_str_t){NULL, 0};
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
    const editorial_rule_zone_set *zone = state->has_zone != 0u ? &state->zone : NULL;
    if (event->has_core == 0u) return;
    if (!pc_utc_to_local_date(zone, event->start_utc, &dest->start_local)) return;
    dest->has_start_local = 1u;
    if (event->end_utc > event->start_utc && pc_utc_to_local_date(zone, event->end_utc, &dest->end_local)) {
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
