#include <string.h>

#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"

uint32_t pub_follow_find_action_key(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                    uint8_t channel) {
    uint32_t limit = state->action_count <= PUB_FOLLOW_ACTION_CAP ? state->action_count : PUB_FOLLOW_ACTION_CAP;
    for (uint32_t index = 0; index < limit; index++) {
        const pub_follow_action *item = &state->actions[index];
        if (item->channel != channel) continue;
        if (memcmp(item->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) return index;
    }
    return PUB_FOLLOW_ACTION_CAP;
}

uint32_t pub_follow_find_action_old(const pub_follow_state *state, const uint8_t old_pub_id[EDITORIAL_ID_BYTES],
                                    uint8_t channel) {
    uint32_t limit = state->action_count <= PUB_FOLLOW_ACTION_CAP ? state->action_count : PUB_FOLLOW_ACTION_CAP;
    for (uint32_t index = 0; index < limit; index++) {
        const pub_follow_action *item = &state->actions[index];
        if (item->channel != channel || item->operation != EDITORIAL_FOLLOW_OP_EDIT) continue;
        if (memcmp(item->old_pub_id, old_pub_id, EDITORIAL_ID_BYTES) == 0) return index;
    }
    return PUB_FOLLOW_ACTION_CAP;
}

uint32_t pub_follow_find_mark(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                              uint8_t channel) {
    uint32_t limit = state->mark_count <= PUB_FOLLOW_MARK_CAP ? state->mark_count : PUB_FOLLOW_MARK_CAP;
    for (uint32_t index = 0; index < limit; index++) {
        const pub_follow_mark *item = &state->marks[index];
        if (item->used == 0 || item->channel != channel) continue;
        if (memcmp(item->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) return index;
    }
    return PUB_FOLLOW_MARK_CAP;
}

uint32_t pub_follow_count(const pub_follow_state *state) {
    if (state == NULL) return 0u;
    return state->action_count > PUB_FOLLOW_ACTION_CAP ? PUB_FOLLOW_ACTION_CAP : state->action_count;
}

uint32_t pub_follow_mark_count(const pub_follow_state *state) {
    if (state == NULL) return 0u;
    return state->mark_count > PUB_FOLLOW_MARK_CAP ? PUB_FOLLOW_MARK_CAP : state->mark_count;
}

uint32_t pub_follow_dropped(const pub_follow_state *state) {
    return state == NULL ? 0u : state->dropped;
}

const pub_follow_action *pub_follow_action_for(const pub_follow_state *state,
                                               const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    uint32_t index;
    if (state == NULL || pub_id == NULL) return NULL;
    index = pub_follow_find_action_key(state, pub_id, channel);
    return index == PUB_FOLLOW_ACTION_CAP ? NULL : &state->actions[index];
}

const pub_follow_action *pub_follow_action_for_old(const pub_follow_state *state,
                                                   const uint8_t old_pub_id[EDITORIAL_ID_BYTES],
                                                   uint8_t channel) {
    uint32_t index;
    if (state == NULL || old_pub_id == NULL) return NULL;
    index = pub_follow_find_action_old(state, old_pub_id, channel);
    return index == PUB_FOLLOW_ACTION_CAP ? NULL : &state->actions[index];
}

const pub_follow_mark *pub_follow_mark_for(const pub_follow_state *state,
                                           const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    uint32_t index;
    if (state == NULL || pub_id == NULL) return NULL;
    index = pub_follow_find_mark(state, pub_id, channel);
    if (index == PUB_FOLLOW_MARK_CAP || state->marks[index].state == PUB_FOLLOW_MARK_SEEN) return NULL;
    return &state->marks[index];
}

bool pub_follow_seen_by_person(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const uint32_t index = pub_follow_find_mark(state, pub_id, channel);
    return index < PUB_FOLLOW_MARK_CAP && state->marks[index].state == PUB_FOLLOW_MARK_SEEN;
}
