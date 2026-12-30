#include <string.h>

#include "systems/posting/editorial/posts/src/posts_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

void posts_posts_on_post_images(posts_state *state, const ev_head *head, const editorial_post_images_set *event,
                                ev_bytes tail) {
    if (state == NULL || head == NULL || event == NULL) return;
    if (!posts_apply_post_images(state, event, tail) && state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

bool posts_fold_post_images(posts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_images_set event;
    uint32_t fixed = sizeof event;
    if (head->len < fixed) return false;
    memcpy(&event, payload, sizeof event);
    return posts_apply_post_images(state, &event, (ev_bytes){.bytes = payload + fixed, .len = head->len - fixed});
}

static bool posts_live_valid(const editorial_pub_live *event, ev_bytes tail) {
    if (event->remote_id_bytes > EDITORIAL_REMOTE_ID_MAX || event->url_bytes > EDITORIAL_URL_MAX) return false;
    if (tail.len != (uint32_t)event->remote_id_bytes + event->url_bytes) return false;
    return posts_is_zero(event->reserved, sizeof event->reserved);
}

static bool posts_is_the_live_one(const posts_entry *entry, const editorial_pub_live *event) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (entry->state == 0 || entry->channel != event->channel || !posting_approval_has_no_event(entry->event_id)) return false;
    if (!publications_key(entry->post_id, entry->revision, entry->channel, pub_id)) return false;
    return memcmp(pub_id, event->pub_id, sizeof pub_id) == 0;
}

void posts_posts_on_pub_live(posts_state *state, const ev_head *head, const editorial_pub_live *event, ev_bytes tail) {
    if (state == NULL || head == NULL || event == NULL || !posts_live_valid(event, tail)) return;
    for (size_t slot = 0; slot < POSTS_CAP; slot++) {
        if (posts_is_the_live_one(&state->entries[slot], event)) state->entries[slot].is_live = 1u;
    }
}

static bool posts_loses_approval(const posts_state *state, const posts_entry *entry, const posting_pictures_change *change) {
    if (entry->is_live != 0) return false;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    return posting_pictures_would_change(posts_pictures_of(state, entry), entry->images, entry->image_count, change);
}

static void posts_emit_picture_stale(ev_out *out, const ev_head *head, const posts_entry *entry) {
    editorial_post_stale fact = {.cause_event_seq = head->seq, .revision = entry->revision,
                                 .reason = EDITORIAL_STALE_EVENT_CHANGED};
    memcpy(fact.post_id, entry->post_id, sizeof fact.post_id);
    posts_emit_post_stale(out, &fact);
}

void posts_on_post_images_set(const ev_view *view, const ev_head *head, const editorial_post_images_set *event, ev_out *out) {
    const posts_state *state = posts_read_posts(view);
    ev_bytes tail = {.bytes = NULL, .len = 0};
    posting_pictures_change change;
    uint32_t written = 0;
    tail.bytes = ev_view_tail(view, &tail.len);
    change = posting_pictures_change_of(event, tail.bytes, tail.len);
    if (state == NULL || posts_pictures_check(state, event, tail) != POSTING_PICTURES_OK) return;
    for (size_t slot = 0; slot < POSTS_CAP && written < POSTS_PICTURE_STALES_MAX; slot++) {
        const posts_entry *entry = &state->entries[slot];
        if (entry->state == 0 || memcmp(entry->event_id, event->event_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!posts_loses_approval(state, entry, &change)) continue;
        posts_emit_picture_stale(out, head, entry);
        written += 1u;
    }
}
