#include <stddef.h>
#include <string.h>

#include "systems/posting/shared/posting_book/posting_book.h"

static const uint32_t MARKS_NONE = UINT32_MAX;

void posting_book_start_post(posting_book_post *post, const posting_book_new_post *draft) {
    posting_book_start_revision(post, draft->post_id);
    post->event_start_utc = draft->event_start_utc;
    memcpy(post->post_id, draft->post_id, POSTING_BOOK_ID_BYTES);
    memcpy(post->event_id, draft->event_id, POSTING_BOOK_ID_BYTES);
    post->order = draft->order;
    post->revision = draft->revision;
    post->pictures_utc = draft->pictures_utc;
    post->text_bytes = draft->text_bytes;
    post->channel = draft->channel;
    post->brand = draft->brand;
    post->kind = draft->kind;
    post->image_count = draft->image_count;
    memcpy(post->lang, draft->lang, POSTING_BOOK_LANG_BYTES);
    post->state = POSTING_BOOK_POST_DRAFT;
    memcpy(post->images, draft->images, POSTING_BOOK_IMAGES_BYTES);
    if (draft->text_bytes > 0 && draft->text != NULL) memcpy(post->text, draft->text, draft->text_bytes);
    post->used = 1;
}

static bool keeps_sent(const posting_book_pub *pub, const posting_book_new_pub *send) {
    if (memcmp(pub->pub_id, send->pub_id, POSTING_BOOK_ID_BYTES) != 0) return false;
    return send->due_utc == 0 || posting_book_is_unclear(pub, true);
}

bool posting_book_start_pub(posting_book_pub *pub, const posting_book_new_pub *send) {
    bool again = keeps_sent(pub, send);
    if (!again) memset(&pub->sent, 0, sizeof pub->sent);
    memset(pub, 0, offsetof(posting_book_pub, sent));
    memcpy(pub->pub_id, send->pub_id, POSTING_BOOK_ID_BYTES);
    memcpy(pub->post_id, send->post_id, POSTING_BOOK_ID_BYTES);
    pub->due_utc = send->due_utc;
    pub->order = send->order;
    pub->revision = send->revision;
    pub->channel = send->channel;
    pub->mode = send->mode;
    pub->state = POSTING_BOOK_PUB_DUE;
    pub->used = 1;
    return again;
}

void posting_book_note_handed(posting_book_pub *pubs, uint8_t channel) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        posting_book_pub *pub = &pubs[slot];
        if (pub->used == 0 || pub->channel != channel) continue;
        if (pub->state == POSTING_BOOK_PUB_DUE || pub->state == POSTING_BOOK_PUB_IN_FLIGHT) pub->is_handed = 1;
    }
}

void posting_book_plan(posting_book_post *post, int64_t due_utc) {
    post->state = POSTING_BOOK_POST_SCHEDULED;
    post->due_utc = due_utc;
    post->is_kept_back = 0;
    post->missed = 0;
    post->held = 0;
}

void posting_book_keep_back(posting_book_post *posts, uint8_t channel, const posting_channel_mode_change *change) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_POSTS; slot++) {
        posting_book_post *post = &posts[slot];
        if (post->used == 0 || post->channel != channel || post->state != POSTING_BOOK_POST_SCHEDULED) continue;
        if (posting_channel_mode_keeps_back(change, post->due_utc)) post->is_kept_back = 1;
    }
}

void posting_book_note_again(posting_book_post *posts, const posting_book_pub *pub) {
    uint32_t slot = posting_book_find_revision(posts, pub->post_id, pub->revision);
    if (slot != MARKS_NONE) posts[slot].sent_again = 1;
}

void posting_book_end_live(posting_book_post *post, bool stays_online) {
    if (post->is_live == 0 && post->older_live == POSTING_BOOK_LIVE_LEAVING) return;
    if (post->is_live != 0 || post->older_live != 0) post->older_live = stays_online ? POSTING_BOOK_LIVE_KEPT : POSTING_BOOK_LIVE_LEAVING;
    post->is_live = 0;
}

static uint32_t newest_message(const posting_book_post *posts, const posting_book_pub *pubs, const posting_book_send *send) {
    const posting_book_pub *online = posting_book_online(pubs, send->post_id);
    return online != NULL && online->revision > send->revision ? MARKS_NONE : posting_book_find_post(posts, send->post_id);
}

void posting_book_note_leaving(posting_book_post *posts, const posting_book_pub *pubs, const posting_book_send *send) {
    const uint32_t slot = newest_message(posts, pubs, send);
    if (slot != MARKS_NONE) posting_book_end_live(&posts[slot], false);
}

void posting_book_still_leaving(posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    const uint32_t slot = posting_book_find_post(posts, post_id);
    if (slot != MARKS_NONE && posts[slot].older_live == POSTING_BOOK_LIVE_LEAVING) posts[slot].is_live = 0;
}

void posting_book_take_offline(posting_book_post *posts, const posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES],
                               uint32_t revision) {
    const uint32_t slot = newest_message(posts, pubs, &(posting_book_send){.post_id = post_id, .revision = revision});
    if (slot == MARKS_NONE) return;
    posts[slot].is_live = 0;
    posts[slot].older_live = 0;
}

void posting_book_note_told_gone(posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    uint32_t slot = posting_book_find_post(posts, post_id);
    if (slot == MARKS_NONE) return;
    if (posts[slot].is_live != 0 || posts[slot].older_live != 0) posts[slot].sent_again = 1;
}

uint8_t posting_book_sends_picture(const posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES], uint32_t revision) {
    uint32_t slot = posting_book_find_revision(posts, post_id, revision);
    return slot != MARKS_NONE && posts[slot].image_count > 0 ? 1 : 0;
}

uint8_t posting_book_picture_online(const posting_book_post *posts, const posting_book_pub *pubs,
                                    const uint8_t old_pub_id[POSTING_BOOK_ID_BYTES], const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    uint32_t slot = posting_book_find_pub(pubs, old_pub_id);
    if (slot != MARKS_NONE) return pubs[slot].has_picture;
    slot = posting_book_find_post(posts, post_id);
    return slot == MARKS_NONE ? 0 : posts[slot].live_picture;
}

void posting_book_note_withdrawn(posting_book_pub *pubs, const posting_book_send *send, uint8_t reason) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        posting_book_pub *pub = &pubs[slot];
        if (pub->used == 0 || pub->is_final != 0 || pub->due_utc == 0 || pub->state == POSTING_BOOK_PUB_LIVE) continue;
        if (pub->revision > send->revision || memcmp(pub->post_id, send->post_id, POSTING_BOOK_ID_BYTES) != 0) continue;
        pub->sent.withdrawn_for = reason;
    }
}
