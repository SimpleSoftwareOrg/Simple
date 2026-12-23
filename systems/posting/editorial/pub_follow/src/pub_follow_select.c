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

static const pub_follow_action *open_deletion(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                              uint8_t channel) {
    const pub_follow_action *action = pub_follow_action_for(state, pub_id, channel);
    if (action == NULL || action->operation != CHANNELS_OP_DELETE) return NULL;
    return pub_follow_mark_for(state, pub_id, channel) == NULL ? action : NULL;
}

bool pub_follow_deletion_lost(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = open_deletion(state, pub_id, channel);
    return action != NULL && action->status == PUB_FOLLOW_STATUS_UNKNOWN;
}

bool pub_follow_deletion_refused(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = open_deletion(state, pub_id, channel);
    return action != NULL && action->status == PUB_FOLLOW_STATUS_FAILED;
}

bool pub_follow_may_ask_again(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = open_deletion(state, pub_id, channel);
    return action != NULL && action->status == PUB_FOLLOW_STATUS_FAILED && action->asked_again == 0;
}

bool pub_follow_deletion_waits(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = open_deletion(state, pub_id, channel);
    return action != NULL && (action->status == PUB_FOLLOW_STATUS_PENDING || action->status == PUB_FOLLOW_STATUS_IN_FLIGHT);
}

bool pub_follow_change_refused(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = pub_follow_action_for(state, pub_id, channel);
    const pub_follow_action *before;
    if (action == NULL || action->operation != CHANNELS_OP_EDIT) return false;
    if (action->status != PUB_FOLLOW_STATUS_FAILED || action->reason == 0) return false;
    before = pub_follow_action_for(state, action->old_pub_id, channel);
    if (before != NULL && (before->operation == CHANNELS_OP_DELETE || pub_follow_left_to_person(before))) return false;
    return pub_follow_mark_for(state, action->old_pub_id, channel) == NULL;
}

static bool ended_without_success(const pub_follow_action *action) {
    return action->status == PUB_FOLLOW_STATUS_UNKNOWN || action->status == PUB_FOLLOW_STATUS_FAILED ||
           action->status == PUB_FOLLOW_STATUS_MANUAL;
}

bool pub_follow_waits_for_a_person(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = pub_follow_action_for(state, pub_id, channel);
    if (action == NULL || pub_follow_mark_for(state, pub_id, channel) != NULL) return false;
    if (action->operation == CHANNELS_OP_DELETE) return ended_without_success(action);
    return pub_follow_left_to_person(action);
}

static bool stays_online(const pub_follow_state *state, const publications_record *record) {
    const pub_follow_action *action = pub_follow_action_for(state, record->pub_id, record->channel);
    if (pub_follow_mark_for(state, record->pub_id, record->channel) != NULL) return false;
    return action == NULL || action->operation != CHANNELS_OP_DELETE;
}

static const publications_record *only_message_left(const pub_follow_state *state, const publications_book *book,
                                                    const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t status) {
    const publications_record *left = NULL;
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(book, index);
        const pub_follow_action *action;
        if (record == NULL || record->state != EDITORIAL_PUB_LIVE_STATE) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (stays_online(state, record)) return NULL;
        action = open_deletion(state, record->pub_id, record->channel);
        if (action != NULL && action->status == status) left = record;
    }
    return left;
}

const publications_record *pub_follow_open_loss(const pub_follow_state *state, const publications_book *book,
                                                const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return only_message_left(state, book, post_id, PUB_FOLLOW_STATUS_UNKNOWN);
}

const publications_record *pub_follow_open_refusal(const pub_follow_state *state, const publications_book *book,
                                                   const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return only_message_left(state, book, post_id, PUB_FOLLOW_STATUS_FAILED);
}
