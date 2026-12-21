#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"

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
    return index == PUB_FOLLOW_MARK_CAP ? NULL : &state->marks[index];
}
