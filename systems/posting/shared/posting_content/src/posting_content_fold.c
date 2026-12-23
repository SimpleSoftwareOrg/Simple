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
    uint8_t earlier_why = post->earlier_why;
    posting_route_setup setup = post->setup;
    uint8_t older_live = post->older_live != 0 ? post->older_live : post->is_live;
    uint8_t live_picture = post->live_picture;
    bool same = post->used != 0 && memcmp(post->post_id, event->post_id, EDITORIAL_ID_BYTES) == 0;
    memset(post, 0, sizeof *post);
    if (!same) return;
    post->older_live = older_live;
    post->earlier_why = earlier_why;
    post->live_picture = live_picture;
    post->approved_button = approved;
    post->button_known = known;
    post->setup = setup;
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
    state->posts[slot].missed = 0;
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

static void end_live(const posting_content_state *state, posting_content_post *post) {
    bool stays = pc_channel_has(state, post->channel, EDITORIAL_CHAN_CAN_EDIT) &&
                 !pc_channel_has(state, post->channel, EDITORIAL_CHAN_CAN_DELETE);
    post->older_live = stays && (post->is_live != 0 || post->older_live != 0) ? POSTING_CONTENT_LIVE_KEPT : 0;
    post->is_live = 0;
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
    end_live(state, &state->posts[slot]);
}

static uint8_t sends_picture(const posting_content_state *state, const editorial_pub_due *event) {
    uint32_t slot = pc_find_post(state, event->post_id);
    if (slot == PC_NO_SLOT || state->posts[slot].revision != event->revision) return 0;
    return state->posts[slot].image_count > 0 ? 1 : 0;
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
    state->pubs[slot].has_picture = sends_picture(state, event);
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
    state->posts[slot].live_picture = pub->has_picture;
    if (pub->revision >= state->posts[slot].revision) state->posts[slot].is_live = 1;
    else if (state->posts[slot].older_live == 0) state->posts[slot].older_live = 1;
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

void posting_content_book_on_ibase(void *raw, const ev_head *head, const editorial_image_base_set *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_pictures_base_rc taken;
    (void)head;
    if (event->base_bytes > POSTING_CONTENT_IMAGE_BASE_MAX || event->base_bytes != tail.len ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    taken = posting_pictures_take_base(state->image_base, &state->image_base_bytes, tail.bytes, event->base_bytes);
    state->has_image_base = state->image_base_bytes != 0 ? 1u : 0u;
    if (taken == POSTING_PICTURES_BASE_REFUSED) pc_bump_unapplied(state);
    if (taken == POSTING_PICTURES_BASE_CHANGED) state->changes.base += 1u;
}

void posting_content_book_on_zone(void *raw, const ev_head *head, const editorial_rule_zone_set *event) {
    posting_content_state *state = raw;
    posting_zone_setting setting = pc_zone_setting(event);
    (void)head;
    if (!posting_zone_valid(&setting)) { pc_bump_unapplied(state); return; }
    if (state->has_zone != 0 && memcmp(&state->zone, event, sizeof *event) == 0) return;
    state->zone = *event;
    state->has_zone = 1;
    state->changes.zone += 1u;
}
