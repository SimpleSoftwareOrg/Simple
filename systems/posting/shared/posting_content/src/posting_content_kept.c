#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

void pc_keep_hash(posting_content_state *state, uint32_t slot) {
    const posting_send_facts facts = pc_facts_of(state, state->posts[slot].channel);
    posting_send_keep_hash(&facts, &state->posts[slot]);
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
