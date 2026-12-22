#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

void pc_bump_unapplied(posting_content_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied++;
}

uint64_t pc_take_order(posting_content_state *state) {
    if (state->next_order < UINT64_MAX) state->next_order++;
    return state->next_order;
}

static bool post_is_pinned(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_PUBS_CAP; idx++) {
        const posting_content_pub *pub = &state->pubs[idx];
        if (pub->used != 0 && pub->is_final == 0 && memcmp(pub->post_id, post_id, EDITORIAL_ID_BYTES) == 0) {
            return true;
        }
    }
    return false;
}

uint32_t pc_find_post(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_POSTS_CAP; idx++) {
        if (state->posts[idx].used != 0 && memcmp(state->posts[idx].post_id, post_id, EDITORIAL_ID_BYTES) == 0) return idx;
    }
    return PC_NO_SLOT;
}

static uint32_t find_evict_post(const posting_content_state *state, bool inactive_only) {
    uint32_t best = PC_NO_SLOT;
    uint64_t best_order = UINT64_MAX;
    for (uint32_t idx = 0; idx < POSTING_CONTENT_POSTS_CAP; idx++) {
        const posting_content_post *post = &state->posts[idx];
        bool inactive = post->state == EDITORIAL_POST_STALE_STATE ||
                        post->state == EDITORIAL_POST_REJECTED_STATE ||
                        post->state == EDITORIAL_POST_WITHDRAWN_STATE;
        if (post->used == 0 || (inactive_only && !inactive)) continue;
        if (post_is_pinned(state, post->post_id)) continue;
        if (post->order < best_order) {
            best_order = post->order;
            best = idx;
        }
    }
    return best;
}

uint32_t pc_alloc_post(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = pc_find_post(state, post_id);
    if (slot != PC_NO_SLOT) return slot;
    for (uint32_t idx = 0; idx < POSTING_CONTENT_POSTS_CAP; idx++) {
        if (state->posts[idx].used == 0) return idx;
    }
    slot = find_evict_post(state, true);
    if (slot == PC_NO_SLOT) slot = find_evict_post(state, false);
    if (slot != PC_NO_SLOT) return slot;
    if (state->posts_dropped < UINT32_MAX) state->posts_dropped++;
    return PC_NO_SLOT;
}

uint32_t pc_find_pub(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_PUBS_CAP; idx++) {
        if (state->pubs[idx].used != 0 && memcmp(state->pubs[idx].pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) return idx;
    }
    return PC_NO_SLOT;
}

static uint32_t find_evict_pub(const posting_content_state *state, bool failed_only) {
    uint32_t best = PC_NO_SLOT;
    uint64_t best_order = UINT64_MAX;
    for (uint32_t idx = 0; idx < POSTING_CONTENT_PUBS_CAP; idx++) {
        const posting_content_pub *pub = &state->pubs[idx];
        if (pub->used == 0 || pub->is_final == 0) continue;
        if (failed_only && pub->state != EDITORIAL_PUB_FAILED_STATE) continue;
        if (pub->final_order < best_order) {
            best_order = pub->final_order;
            best = idx;
        }
    }
    return best;
}

uint32_t pc_alloc_pub(posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = pc_find_pub(state, pub_id);
    if (slot != PC_NO_SLOT) return slot;
    for (uint32_t idx = 0; idx < POSTING_CONTENT_PUBS_CAP; idx++) {
        if (state->pubs[idx].used == 0) return idx;
    }
    slot = find_evict_pub(state, true);
    if (slot == PC_NO_SLOT) slot = find_evict_pub(state, false);
    if (slot != PC_NO_SLOT) return slot;
    if (state->pubs_dropped < UINT32_MAX) state->pubs_dropped++;
    return PC_NO_SLOT;
}

static bool draft_valid(const editorial_post_drafted *event, ev_bytes tail) {
    if (pc_all_zero(event->post_id, EDITORIAL_ID_BYTES) || event->revision == 0) return false;
    if (event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->text_bytes > EDITORIAL_TEXT_MAX || event->text_bytes != tail.len) return false;
    if (event->image_count > EDITORIAL_IMAGES_MAX || !pc_valid_lang(event->lang)) return false;
    return pc_all_zero(event->reserved, sizeof event->reserved);
}

static void start_revision(posting_content_post *post, const editorial_post_drafted *event) {
    posting_content_button approved = post->approved_button;
    uint8_t known = post->button_known;
    uint8_t older_live = post->is_live != 0 || post->older_live != 0 ? 1u : 0u;
    bool same = post->used != 0 && memcmp(post->post_id, event->post_id, EDITORIAL_ID_BYTES) == 0;
    memset(post, 0, sizeof *post);
    if (!same) return;
    post->older_live = older_live;
    post->approved_button = approved;
    post->button_known = known;
}

static void fill_post_fields(posting_content_post *post, const editorial_post_drafted *event,
                             ev_bytes tail, uint64_t order) {
    start_revision(post, event);
    post->event_start_utc = event->event_start_utc;
    memcpy(post->post_id, event->post_id, EDITORIAL_ID_BYTES);
    memcpy(post->event_id, event->event_id, EDITORIAL_ID_BYTES);
    post->order = order;
    post->revision = event->revision;
    post->text_bytes = event->text_bytes;
    post->channel = event->channel;
    post->brand = event->brand;
    post->kind = event->kind;
    post->image_count = event->image_count;
    memcpy(post->lang, event->lang, EDITORIAL_LANG_BYTES);
    post->state = EDITORIAL_POST_DRAFT;
    memcpy(post->images, event->images, EDITORIAL_IMAGES_BYTES);
    if (event->text_bytes > 0 && tail.bytes != NULL) memcpy(post->text, tail.bytes, event->text_bytes);
    post->used = 1;
}

void posting_content_book_on_draft(void *raw, const ev_head *head, const editorial_post_drafted *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    posting_event_times_see(&state->times, head->time_us);
    if (!draft_valid(event, tail)) { pc_bump_unapplied(state); return; }
    slot = pc_alloc_post(state, event->post_id);
    if (slot == PC_NO_SLOT) return;
    fill_post_fields(&state->posts[slot], event, tail, pc_take_order(state));
}

static void mark_post_inactive(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                               uint32_t revision, uint8_t new_state) {
    uint32_t slot = pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT || state->posts[slot].revision != revision) return;
    pc_drop_approval(state, slot);
    state->posts[slot].state = new_state;
    state->posts[slot].final_order = pc_take_order(state);
}

void posting_content_book_on_stale(void *raw, const ev_head *head, const editorial_post_stale *event) {
    posting_content_state *state = raw;
    (void)head;
    if (!pc_all_zero(event->reserved, sizeof event->reserved)) { pc_bump_unapplied(state); return; }
    mark_post_inactive(state, event->post_id, event->revision, EDITORIAL_POST_STALE_STATE);
}

void posting_content_book_on_appr(void *raw, const ev_head *head, const editorial_post_approved *event) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (event->revision == 0 || event->person == 0) { pc_bump_unapplied(state); return; }
    slot = pc_find_post(state, event->post_id);
    if (slot == PC_NO_SLOT || state->posts[slot].revision != event->revision) return;
    pc_take_approval(state, slot, event->content_hash);
}

void posting_content_book_on_sched(void *raw, const ev_head *head, const editorial_post_scheduled *event) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (!pc_all_zero(event->reserved, sizeof event->reserved)) { pc_bump_unapplied(state); return; }
    slot = pc_find_post(state, event->post_id);
    if (slot == PC_NO_SLOT || state->posts[slot].revision != event->revision) return;
    state->posts[slot].state = EDITORIAL_POST_SCHEDULED_STATE;
}

void posting_content_book_on_rej(void *raw, const ev_head *head, const editorial_post_rejected *event,
                                 ev_bytes tail) {
    posting_content_state *state = raw;
    (void)head;
    if (event->note_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    mark_post_inactive(state, event->post_id, event->revision, EDITORIAL_POST_REJECTED_STATE);
}

void posting_content_book_on_wdr(void *raw, const ev_head *head, const editorial_post_withdrawn *event,
                                 ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (event->note_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    mark_post_inactive(state, event->post_id, event->revision, EDITORIAL_POST_WITHDRAWN_STATE);
    slot = pc_find_post(state, event->post_id);
    if (event->reason != EDITORIAL_WITHDRAW_PERSON || slot == PC_NO_SLOT) return;
    if (state->posts[slot].revision != event->revision) return;
    state->posts[slot].is_live = 0;
    state->posts[slot].older_live = 0;
}

static void fill_pub_due(posting_content_pub *pub, const editorial_pub_due *event, uint64_t order) {
    memset(pub, 0, sizeof *pub);
    memcpy(pub->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    memcpy(pub->post_id, event->post_id, EDITORIAL_ID_BYTES);
    pub->due_utc = event->due_utc;
    pub->order = order;
    pub->revision = event->revision;
    pub->channel = event->channel;
    pub->mode = event->mode;
    pub->state = EDITORIAL_PUB_DUE_STATE;
    pub->used = 1;
}

void posting_content_book_on_pdue(void *raw, const ev_head *head, const editorial_pub_due *event) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (pc_all_zero(event->pub_id, EDITORIAL_ID_BYTES) || event->revision == 0 ||
        event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX ||
        event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) {
        pc_bump_unapplied(state);
        return;
    }
    slot = pc_alloc_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    fill_pub_due(&state->pubs[slot], event, pc_take_order(state));
}

void posting_content_book_on_pflt(void *raw, const ev_head *head, const editorial_pub_in_flight *event) {
    posting_content_state *state = raw;
    uint32_t slot = pc_find_pub(state, event->pub_id);
    (void)head;
    if (slot == PC_NO_SLOT) return;
    state->pubs[slot].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    state->pubs[slot].is_final = 0;
}

static bool pub_live_valid(const editorial_pub_live *event, ev_bytes tail) {
    uint32_t sum = (uint32_t)event->remote_id_bytes + (uint32_t)event->url_bytes;
    if (event->remote_id_bytes > EDITORIAL_REMOTE_ID_MAX || event->url_bytes > EDITORIAL_URL_MAX) return false;
    return sum == tail.len && pc_all_zero(event->reserved, sizeof event->reserved);
}

static void mark_post_live(posting_content_state *state, const posting_content_pub *pub) {
    uint32_t slot = pc_find_post(state, pub->post_id);
    if (slot == PC_NO_SLOT) return;
    if (pub->revision < state->posts[slot].revision) state->posts[slot].older_live = 1;
    else state->posts[slot].is_live = 1;
}

void posting_content_book_on_plive(void *raw, const ev_head *head, const editorial_pub_live *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    posting_content_pub *pub;
    (void)head;
    if (!pub_live_valid(event, tail)) { pc_bump_unapplied(state); return; }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    pub = &state->pubs[slot];
    pub->state = EDITORIAL_PUB_LIVE_STATE;
    mark_post_live(state, pub);
    pub->is_final = 1;
    pub->final_order = pc_take_order(state);
    if (event->remote_id_bytes > 0 && tail.bytes != NULL) {
        memcpy(pub->remote_id, tail.bytes, event->remote_id_bytes);
        pub->remote_id_bytes = event->remote_id_bytes;
    }
}

void posting_content_book_on_pfail(void *raw, const ev_head *head, const editorial_pub_failed *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (event->error_bytes != tail.len || event->retryable > 1 ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    state->pubs[slot].state = EDITORIAL_PUB_FAILED_STATE;
    state->pubs[slot].retryable = event->retryable;
    state->pubs[slot].is_final = event->retryable == 0 ? 1u : 0u;
    if (event->retryable == 0) state->pubs[slot].final_order = pc_take_order(state);
}

void posting_content_book_on_punk(void *raw, const ev_head *head, const editorial_pub_unknown *event) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (!pc_all_zero(event->reserved, sizeof event->reserved)) { pc_bump_unapplied(state); return; }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    state->pubs[slot].state = EDITORIAL_PUB_UNKNOWN_STATE;
    state->pubs[slot].is_final = 0;
}

void posting_content_book_on_pwait(void *raw, const ev_head *head, const editorial_pub_waits_person *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (event->note_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    state->pubs[slot].state = EDITORIAL_PUB_WAITS_PERSON_STATE;
    state->pubs[slot].is_final = 0;
}

void posting_content_book_on_cset(void *raw, const ev_head *head, const editorial_channel_set *event,
                                  ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_channel *slot;
    posting_event_times_see(&state->times, head->time_us);
    if (event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX || event->enabled > 1 ||
        event->name_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    slot = &state->channels[event->channel - 1u];
    slot->has_set = 1;
    slot->mode = event->mode;
    slot->enabled = event->enabled;
}

void posting_content_book_on_cdesc(void *raw, const ev_head *head, const editorial_channel_desc *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_channel *slot;
    (void)head;
    if (event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX || event->enabled > 1 ||
        event->name_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    slot = &state->channels[event->channel - 1u];
    slot->desc = *event;
    slot->has_desc = 1;
    if (slot->has_set == 0) {
        slot->mode = event->mode;
        slot->enabled = event->enabled;
    }
}

static void fill_route_entry(posting_content_route_entry *slot, const editorial_route_set *event) {
    memset(slot, 0, sizeof *slot);
    slot->lead_s = event->lead_s;
    slot->route_id = event->route_id;
    slot->channel = event->channel;
    slot->brand = event->brand;
    slot->kind_mask = event->kind_mask;
    slot->enabled = event->enabled;
    memcpy(slot->lang, event->lang, EDITORIAL_LANG_BYTES);
    slot->flags = event->flags;
    slot->used = 1;
}

void posting_content_book_on_rset(void *raw, const ev_head *head, const editorial_route_set *event) {
    posting_content_state *state = raw;
    posting_event_times_see(&state->times, head->time_us);
    if (event->route_id < 1 || event->route_id > EDITORIAL_ROUTES_MAX ||
        event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX ||
        event->enabled > 1 || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    fill_route_entry(&state->routes[event->route_id - 1u], event);
}

static bool route_id_bytes_ok(const unsigned char *bytes, uint8_t len) {
    if (len == 0 || len > POSTING_CONTENT_ROUTE_ID_BYTES || bytes == NULL) return false;
    for (uint8_t idx = 0; idx < len; idx++) {
        if (bytes[idx] < 0x21u || bytes[idx] > 0x7Eu) return false;
    }
    return true;
}

static bool parse_one_route_id(uint8_t kind, const unsigned char *bytes, uint8_t slice_len,
                               posting_content_route_id *item) {
    if (kind == 0 && slice_len == 0) return true;
    if (kind < 1 || kind > EDITORIAL_ROUTE_ID_KIND_MAX) return false;
    if (!route_id_bytes_ok(bytes, slice_len)) return false;
    item->kind = kind;
    item->len = slice_len;
    memcpy(item->value, bytes, slice_len);
    return true;
}

static bool parse_route_ids(const editorial_route_ids_set *event, ev_bytes tail,
                            posting_content_route_ids *dest) {
    uint8_t lens[EDITORIAL_ROUTE_IDS_MAX] = {event->len_0, event->len_1, event->len_2, event->len_3};
    uint32_t offset = 0;
    uint32_t total = (uint32_t)lens[0] + lens[1] + lens[2] + lens[3];
    if (total != tail.len) return false;
    memset(dest, 0, sizeof *dest);
    for (uint8_t idx = 0; idx < EDITORIAL_ROUTE_IDS_MAX; idx++) {
        const unsigned char *ptr = tail.bytes != NULL ? tail.bytes + offset : NULL;
        if (idx >= event->id_count && (event->kinds[idx] != 0 || lens[idx] != 0)) return false;
        if (idx < event->id_count && event->kinds[idx] == 0) return false;
        if (!parse_one_route_id(event->kinds[idx], ptr, lens[idx], &dest->items[idx])) return false;
        offset += lens[idx];
    }
    dest->present = 1;
    dest->count = event->id_count;
    dest->channel = event->channel;
    dest->route_id = event->route_id;
    return true;
}

void posting_content_book_on_rids(void *raw, const ev_head *head, const editorial_route_ids_set *event,
                                  ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_route_ids parsed;
    (void)head;
    if (event->route_id > EDITORIAL_ROUTES_MAX || event->channel < 1 ||
        event->channel > EDITORIAL_CHANNELS_MAX || event->id_count > EDITORIAL_ROUTE_IDS_MAX ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    if (!parse_route_ids(event, tail, &parsed)) { pc_bump_unapplied(state); return; }
    if (event->route_id == 0) state->channel_route_ids[event->channel - 1u] = parsed;
    else state->route_slot_ids[event->route_id - 1u] = parsed;
}

void posting_content_book_on_rstory(void *raw, const ev_head *head, const editorial_route_story_set *event) {
    posting_content_state *state = raw; uint8_t value; (void)head;
    if (event == NULL || event->route_id > EDITORIAL_ROUTES_MAX || event->channel < 1 ||
        event->channel > EDITORIAL_CHANNELS_MAX || event->story > 1 ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) { pc_bump_unapplied(state); return; }
    value = event->story != 0 ? 2u : 1u;
    if (event->route_id == 0) state->channel_story[event->channel - 1u] = value; else state->route_story[event->route_id - 1u] = value;
}

static void clear_image_base(posting_content_state *state) {
    memset(state->image_base, 0, sizeof state->image_base);
    state->image_base_bytes = 0;
    state->has_image_base = 0;
}

static bool store_image_base(posting_content_state *state, const unsigned char *bytes, uint16_t len) {
    char candidate[POSTING_CONTENT_IMAGE_BASE_MAX];
    if (bytes == NULL) return false;
    memset(candidate, 0, sizeof candidate);
    memcpy(candidate, bytes, len);
    if (!posting_pictures_address_valid((core_str_t){.ptr = candidate, .len = len}, POSTING_CONTENT_IMAGE_BASE_MAX)) return false;
    clear_image_base(state);
    memcpy(state->image_base, candidate, len);
    state->image_base_bytes = len;
    state->has_image_base = 1;
    return true;
}

void posting_content_book_on_ibase(void *raw, const ev_head *head, const editorial_image_base_set *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    (void)head;
    if (event->base_bytes > POSTING_CONTENT_IMAGE_BASE_MAX || event->base_bytes != tail.len ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    if (event->base_bytes == 0) { clear_image_base(state); return; }
    if (!store_image_base(state, tail.bytes, event->base_bytes)) pc_bump_unapplied(state);
}

void posting_content_book_on_zone(void *raw, const ev_head *head, const editorial_rule_zone_set *event) {
    posting_content_state *state = raw;
    posting_zone_setting setting = pc_zone_setting(event);
    (void)head;
    if (!posting_zone_valid(&setting)) { pc_bump_unapplied(state); return; }
    state->zone = *event;
    state->has_zone = 1;
}
