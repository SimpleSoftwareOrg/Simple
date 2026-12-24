#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

void pc_keep_hash(posting_content_state *state, uint32_t slot) {
    posting_content_post *post = &state->posts[slot];
    posting_content_approval fresh;
    memset(&fresh, 0, sizeof fresh);
    memset(&post->kept, 0, sizeof post->kept);
    if (post->used == 0 || post->has_approval == 0) return;
    post->kept.state = pc_fresh_hash(state, post, &fresh) ? POSTING_BOOK_KEPT_HASH : POSTING_BOOK_KEPT_NO_HASH;
    memcpy(post->kept.hash, fresh.hash, sizeof post->kept.hash);
    memcpy(post->kept.around, fresh.around, sizeof post->kept.around);
}

void pc_keep_hashes_of_event(posting_content_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        if (memcmp(state->posts[slot].event_id, event_id, EDITORIAL_ID_BYTES) == 0) pc_keep_hash(state, slot);
    }
}

void pc_keep_hashes_of_channel(posting_content_state *state, uint8_t channel) {
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        if (state->posts[slot].channel == channel) pc_keep_hash(state, slot);
    }
}

void pc_keep_hashes_without_event(posting_content_state *state) {
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        if (posting_approval_has_no_event(state->posts[slot].event_id)) pc_keep_hash(state, slot);
    }
}
