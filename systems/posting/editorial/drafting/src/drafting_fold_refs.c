#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/drafting/src/drafting_internal.h"

static void update_post_state(drafting_state *data, const uint8_t post_id[EDITORIAL_ID_BYTES],
                              uint32_t revision, uint8_t next_state) {
    drafting_slot slot = drafting_find_post_slot(data, post_id);
    if (!slot.found || data->posts[slot.index].revision != revision) { drafting_bump_unapplied(data); return; }
    data->posts[slot.index].state = next_state;
    if (next_state == EDITORIAL_POST_APPROVED_STATE) data->posts[slot.index].touched |= DRAFTING_TOUCH_APPROVED;
}
static bool drafting_refused(void *state, bool valid) {
    if (!valid) drafting_bump_unapplied(state);
    return !valid;
}
void drafting_state_on_post_stale(void *state, const ev_head *head, const editorial_post_stale *event) {
    (void)head;
    if (state == NULL || event == NULL || drafting_refused(state, drafting_valid_stale(event))) return;
    update_post_state(state, event->post_id, event->revision, EDITORIAL_POST_STALE_STATE);
    if (event->reason == EDITORIAL_STALE_EVENT_CHANGED) drafting_mark_overtaken(state, event);
}
void drafting_state_on_post_appr(void *state, const ev_head *head, const editorial_post_approved *event) {
    (void)head;
    if (state == NULL || event == NULL || drafting_refused(state, event->person != 0)) return;
    update_post_state(state, event->post_id, event->revision, EDITORIAL_POST_APPROVED_STATE);
}
void drafting_state_on_post_sched(void *state, const ev_head *head, const editorial_post_scheduled *event) {
    (void)head;
    if (state == NULL || event == NULL || drafting_refused(state, drafting_valid_scheduled(event))) return;
    update_post_state(state, event->post_id, event->revision, EDITORIAL_POST_SCHEDULED_STATE);
}
void drafting_state_on_post_rej(void *state, const ev_head *head, const editorial_post_rejected *event, ev_bytes tail) {
    (void)head;
    if (state == NULL || event == NULL || drafting_refused(state, drafting_valid_rejected(event, tail))) return;
    update_post_state(state, event->post_id, event->revision, EDITORIAL_POST_REJECTED_STATE);
}
static void forget_the_hiding(drafting_state *data, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        drafting_pub *pub = &data->pubs[index];
        if (pub->used == 0 || memcmp(pub->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if ((pub->attention_mask & DRAFTING_ATTENTION_BITS[EDITORIAL_ATTENTION_EVENT_HIDDEN]) == 0) continue;
        pub->attention_mask ^= DRAFTING_ATTENTION_BITS[EDITORIAL_ATTENTION_EVENT_HIDDEN];
    }
}
void drafting_state_on_post_wdr(void *state, const ev_head *head, const editorial_post_withdrawn *event, ev_bytes tail) {
    (void)head;
    if (state == NULL || event == NULL || drafting_refused(state, drafting_valid_withdrawn(event, tail))) return;
    update_post_state(state, event->post_id, event->revision, EDITORIAL_POST_WITHDRAWN_STATE);
    forget_the_hiding(state, event->post_id);
}

static drafting_slot find_free_pub(const drafting_state *state) {
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        if (state->pubs[index].used == 0) return (drafting_slot){index, true};
    }
    return (drafting_slot){0, false};
}

static void insert_pub(drafting_state *data, const drafting_pub *entry) {
    drafting_slot slot = find_free_pub(data);
    if (!slot.found || data->pub_count >= DRAFTING_PUBS_CAP) { drafting_bump_unapplied(data); return; }
    data->pubs[slot.index] = *entry; data->pub_count += 1u;
}
static bool pub_matches_post(const drafting_post *post, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint8_t raw[EDITORIAL_ID_BYTES + sizeof post->revision + sizeof post->channel]; uint8_t digest[SHA256_BYTES];
    if (post->used == 0 || post->revision == 0 || post->channel < 1u) return false;
    memcpy(raw, post->post_id, EDITORIAL_ID_BYTES);
    memcpy(raw + EDITORIAL_ID_BYTES, &post->revision, sizeof post->revision); raw[EDITORIAL_ID_BYTES + sizeof post->revision] = post->channel;
    return sha256_of(raw, sizeof raw, digest) && memcmp(digest, pub_id, EDITORIAL_ID_BYTES) == 0;
}
static void init_live_entry(const drafting_state *data, const editorial_pub_live *event, drafting_pub *target) {
    memset(target, 0, sizeof *target); memcpy(target->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    target->channel = event->channel; target->state = EDITORIAL_PUB_LIVE_STATE; target->used = 1u;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        const drafting_post *post = &data->posts[index];
        if (!pub_matches_post(post, event->pub_id)) continue;
        memcpy(target->post_id, post->post_id, EDITORIAL_ID_BYTES); target->revision = post->revision; return;
    }
}
void drafting_state_on_pub_due(void *state, const ev_head *head, const editorial_pub_due *event) {
    drafting_state *data = state; drafting_pub entry; (void)head;
    if (data == NULL || event == NULL) return;
    if (!drafting_valid_due(event)) { drafting_bump_unapplied(data); return; }
    if (drafting_find_pub_slot(data, event->pub_id).found) return;
    entry = (drafting_pub){.revision = event->revision, .channel = event->channel, .state = EDITORIAL_PUB_DUE_STATE, .used = 1u};
    memcpy(entry.pub_id, event->pub_id, EDITORIAL_ID_BYTES); memcpy(entry.post_id, event->post_id, EDITORIAL_ID_BYTES);
    insert_pub(data, &entry);
}
void drafting_state_on_pub_live(void *state, const ev_head *head, const editorial_pub_live *event, ev_bytes tail) {
    drafting_state *data = state; drafting_slot slot; drafting_pub entry; (void)head;
    if (data == NULL || event == NULL) return;
    if (!drafting_valid_live(event, tail)) { drafting_bump_unapplied(data); return; }
    slot = drafting_find_pub_slot(data, event->pub_id);
    if (slot.found) { data->pubs[slot.index].state = EDITORIAL_PUB_LIVE_STATE; return; }
    init_live_entry(data, event, &entry); insert_pub(data, &entry);
}
static bool valid_closed_event(const editorial_pub_follow_closed *event) {
    if (event->channel < 1u || event->channel > DRAFTING_CHANNELS_CAP) return false;
    if (event->reason < EDITORIAL_FOLLOW_CLOSED_SUPERSEDED || event->reason > EDITORIAL_FOLLOW_CLOSED_MAX) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved);
}
void drafting_state_on_pub_closed(void *state, const ev_head *head, const editorial_pub_follow_closed *event) {
    drafting_state *data = state; drafting_slot slot; (void)head;
    if (data == NULL || event == NULL || drafting_refused(state, valid_closed_event(event))) return;
    slot = drafting_find_pub_slot(data, event->pub_id);
    if (!slot.found) return;
    memset(&data->pubs[slot.index], 0, sizeof data->pubs[slot.index]); data->pub_count -= 1u;
}
static bool valid_attention_event(const editorial_pub_attention *event) {
    if (event->revision == 0 || event->channel < 1u || event->channel > DRAFTING_CHANNELS_CAP) return false;
    if (event->reason < EDITORIAL_ATTENTION_EVENT_CHANGED || event->reason > EDITORIAL_ATTENTION_ADDRESS_CHANGED) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved);
}
void drafting_state_on_pub_attn(void *state, const ev_head *head, const editorial_pub_attention *event) {
    drafting_state *data = state; (void)head;
    if (data == NULL || event == NULL) return;
    if (!valid_attention_event(event)) { drafting_bump_unapplied(data); return; }
    drafting_slot slot = drafting_find_pub_slot(data, event->pub_id);
    if (!slot.found) { slot = find_free_pub(data); if (!slot.found || data->pub_count >= DRAFTING_PUBS_CAP) { drafting_bump_unapplied(data); return; }
        { drafting_pub *pub = &data->pubs[slot.index]; memcpy(pub, event, sizeof *event);
        pub->state = EDITORIAL_PUB_DUE_STATE; pub->used = 1u; data->pub_count += 1u; } }
    data->pubs[slot.index].attention_mask |= DRAFTING_ATTENTION_BITS[event->reason];
}
void drafting_state_on_tick(void *state, const ev_head *head, const clock_tick *event) {
    drafting_state *data = state; (void)event;
    if (data == NULL || head == NULL) return;
    posting_event_times_tick(&data->times, head->time_us);
    data->last_now_utc = drafting_time_us_to_utc(head->time_us);
    data->has_now = 1u;
    data->wake_s = 0u;
}
void drafting_state_on_wake(void *state, const ev_head *head, const clock_wake *event) {
    drafting_state *data = state; (void)head;
    if (data != NULL && event != NULL) data->wake_s = clockwake_fold(data->wake_s, event);
}
