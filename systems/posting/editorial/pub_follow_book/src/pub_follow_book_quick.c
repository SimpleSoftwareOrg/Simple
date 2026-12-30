#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_write.h"

static core_str_t message_of(const pub_follow_action *action) {
    return (core_str_t){action->remote_id, action->remote_id_bytes};
}

static bool is_newer_of_post(const pub_follow_action *item, const pub_follow_action *landed) {
    return item->channel == landed->channel && item->revision > landed->revision &&
           memcmp(item->post_id, landed->post_id, EDITORIAL_ID_BYTES) == 0;
}

static bool landed_elsewhere(const pub_follow_action *landed, core_str_t number) {
    return number.len != 0 && !message_number_same(message_of(landed), number, true);
}

void pub_follow_point_newer_at(pub_follow_state *state, const pub_follow_action *landed, core_str_t number) {
    const uint32_t count = pub_follow_count(state);
    if (landed_elsewhere(landed, number)) return;
    for (uint32_t index = 0; index < count; index++) {
        pub_follow_action *item = &state->actions[index];
        if (item->operation != EDITORIAL_FOLLOW_OP_EDIT || !is_newer_of_post(item, landed)) continue;
        if (memcmp(item->old_pub_id, landed->old_pub_id, EDITORIAL_ID_BYTES) != 0) continue;
        memcpy(item->old_pub_id, landed->pub_id, EDITORIAL_ID_BYTES);
    }
}

static bool holds_the_message(const pub_follow_action *item) {
    if (item->operation == EDITORIAL_FOLLOW_OP_EDIT) return item->status == PUB_FOLLOW_STATUS_APPLIED;
    return item->operation == EDITORIAL_FOLLOW_OP_DELETE && item->status != PUB_FOLLOW_STATUS_WITHDRAWN;
}

static bool newer_holds_the_message(const pub_follow_state *state, const pub_follow_action *landed) {
    const uint32_t count = pub_follow_count(state);
    for (uint32_t index = 0; index < count; index++) {
        const pub_follow_action *item = &state->actions[index];
        if (!is_newer_of_post(item, landed) || !holds_the_message(item)) continue;
        if (message_number_same(message_of(item), message_of(landed), true)) return true;
    }
    return false;
}

bool pub_follow_stays_after_all(const pub_follow_state *state, const pub_follow_action *landed) {
    const pub_follow_mark *mark = pub_follow_mark_for(state, landed->pub_id, landed->channel);
    const pub_follow_action *before = pub_follow_action_for(state, landed->old_pub_id, landed->channel);
    if (landed->operation != EDITORIAL_FOLLOW_OP_EDIT || mark == NULL || mark->state != PUB_FOLLOW_MARK_SUPERSEDED) return false;
    if (before == NULL || before->operation != EDITORIAL_FOLLOW_OP_DELETE) return false;
    if (before->status != PUB_FOLLOW_STATUS_FAILED && before->status != PUB_FOLLOW_STATUS_UNKNOWN) return false;
    return !newer_holds_the_message(state, landed);
}

bool pub_follow_is_overtaken(const pub_follow_state *state, const pub_follow_action *landed, core_str_t number) {
    if (landed_elsewhere(landed, number)) return false;
    if (pub_follow_deletion_waits(state, landed->old_pub_id, landed->channel)) return true;
    if (pub_follow_mark_for(state, landed->pub_id, landed->channel) != NULL) return false;
    return newer_holds_the_message(state, landed);
}
