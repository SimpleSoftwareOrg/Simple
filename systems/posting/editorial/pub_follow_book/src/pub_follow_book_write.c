#include <string.h>

#include "systems/posting/editorial/pub_follow_book/pub_follow_book_write.h"

void pub_follow_bump_dropped(pub_follow_state *state) {
    if (state != NULL && state->dropped < UINT32_MAX) state->dropped += 1u;
}

pub_follow_action *pub_follow_alloc_action(pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                           uint8_t channel) {
    uint32_t index = pub_follow_find_action_key(state, pub_id, channel);
    pub_follow_action *item;
    if (index < PUB_FOLLOW_ACTION_CAP) return &state->actions[index];
    if (state->action_count >= PUB_FOLLOW_ACTION_CAP) {
        pub_follow_bump_dropped(state);
        return NULL;
    }
    index = state->action_count;
    item = &state->actions[index];
    memset(item, 0, sizeof *item);
    memcpy(item->pub_id, pub_id, EDITORIAL_ID_BYTES);
    item->channel = channel;
    state->action_count = index + 1u;
    return item;
}

void pub_follow_set_mark(pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel,
                         pub_follow_mark_value value) {
    uint32_t index = pub_follow_find_mark(state, pub_id, channel);
    pub_follow_mark *item;
    if (index == PUB_FOLLOW_MARK_CAP) {
        if (state->mark_count >= PUB_FOLLOW_MARK_CAP) {
            pub_follow_bump_dropped(state);
            return;
        }
        index = state->mark_count;
        item = &state->marks[index];
        memset(item, 0, sizeof *item);
        memcpy(item->pub_id, pub_id, EDITORIAL_ID_BYTES);
        item->channel = channel;
        item->used = 1u;
        state->mark_count = index + 1u;
    } else {
        item = &state->marks[index];
    }
    item->state = value.state; item->changed_us = value.changed_us;
}
