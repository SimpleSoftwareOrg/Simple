#include <stddef.h>

#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"

bool pub_follow_left_to_person(const pub_follow_action *action) {
    if (action == NULL || action->status != PUB_FOLLOW_STATUS_MANUAL || action->wanted_again != 0) return false;
    return action->reason == EDITORIAL_FOLLOW_ALERT_PERSON || action->reason == EDITORIAL_FOLLOW_ALERT_REMOVED ||
           action->reason == EDITORIAL_FOLLOW_ALERT_CANCELLED || action->reason >= EDITORIAL_FOLLOW_ALERT_PLACE_MOVED;
}

bool pub_follow_is_withdrawn(const pub_follow_action *action) {
    return action != NULL && action->operation != EDITORIAL_FOLLOW_OP_DELETE && action->withdrawn_for != 0 && action->wanted_again == 0;
}

bool pub_follow_withdrawal_stands(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    return pub_follow_is_withdrawn(pub_follow_action_for(state, pub_id, channel)) && pub_follow_mark_for(state, pub_id, channel) == NULL;
}

uint8_t pub_follow_withdrawn_for(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const uint32_t count = pub_follow_count(state);
    const pub_follow_action *action = pub_follow_action_for(state, pub_id, channel);
    for (uint32_t index = 0; index < count && action != NULL; index++) {
        if (action->withdrawn_for != 0) return action->withdrawn_for;
        if (action->operation != EDITORIAL_FOLLOW_OP_EDIT) return 0;
        action = pub_follow_action_for(state, action->old_pub_id, channel);
    }
    return 0;
}

int64_t pub_follow_wanted_since_us(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const uint32_t count = pub_follow_count(state);
    const pub_follow_action *action = pub_follow_action_for(state, pub_id, channel);
    for (uint32_t index = 0; index < count && action != NULL; index++) {
        if (action->wanted_again != 0) return action->changed_us;
        if (action->operation != EDITORIAL_FOLLOW_OP_EDIT || action->withdrawn_for != 0) return 0;
        action = pub_follow_action_for(state, action->old_pub_id, channel);
    }
    return 0;
}

const pub_follow_action *pub_follow_open_deletion(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = pub_follow_action_for(state, pub_id, channel);
    if (action == NULL || action->operation != EDITORIAL_FOLLOW_OP_DELETE) return NULL;
    return pub_follow_mark_for(state, pub_id, channel) == NULL ? action : NULL;
}

bool pub_follow_deletion_lost(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = pub_follow_open_deletion(state, pub_id, channel);
    return action != NULL && action->status == PUB_FOLLOW_STATUS_UNKNOWN;
}

bool pub_follow_deletion_refused(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = pub_follow_open_deletion(state, pub_id, channel);
    return action != NULL && action->status == PUB_FOLLOW_STATUS_FAILED;
}

bool pub_follow_may_ask_again(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = pub_follow_open_deletion(state, pub_id, channel);
    return action != NULL && action->status == PUB_FOLLOW_STATUS_FAILED && action->asked_again == 0;
}

bool pub_follow_ends_deletion(uint8_t reason) {
    return reason == EDITORIAL_FOLLOW_ALERT_PERSON || reason >= EDITORIAL_FOLLOW_ALERT_PLACE_MOVED;
}

bool pub_follow_deletion_waits(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = pub_follow_open_deletion(state, pub_id, channel);
    return action != NULL && (action->status == PUB_FOLLOW_STATUS_PENDING || action->status == PUB_FOLLOW_STATUS_IN_FLIGHT);
}

bool pub_follow_waits_to_leave(const pub_follow_action *action) {
    if (action == NULL) return false;
    return action->status == PUB_FOLLOW_STATUS_PENDING || (action->status == PUB_FOLLOW_STATUS_IN_FLIGHT && action->reason != 0);
}

bool pub_follow_change_refused(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = pub_follow_action_for(state, pub_id, channel);
    const pub_follow_action *before;
    if (action == NULL || action->operation != EDITORIAL_FOLLOW_OP_EDIT) return false;
    if (action->status != PUB_FOLLOW_STATUS_FAILED || action->reason == 0) return false;
    before = pub_follow_action_for(state, action->old_pub_id, channel);
    if (before != NULL && (before->operation == EDITORIAL_FOLLOW_OP_DELETE || pub_follow_left_to_person(before))) return false;
    return pub_follow_mark_for(state, action->old_pub_id, channel) == NULL;
}

static bool ended_without_success(const pub_follow_action *action) {
    return action->status == PUB_FOLLOW_STATUS_UNKNOWN || action->status == PUB_FOLLOW_STATUS_FAILED ||
           action->status == PUB_FOLLOW_STATUS_MANUAL;
}

bool pub_follow_waits_for_a_person(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = pub_follow_action_for(state, pub_id, channel);
    if (action == NULL || pub_follow_mark_for(state, pub_id, channel) != NULL) return false;
    if (action->operation == EDITORIAL_FOLLOW_OP_DELETE) return ended_without_success(action);
    return pub_follow_left_to_person(action);
}
