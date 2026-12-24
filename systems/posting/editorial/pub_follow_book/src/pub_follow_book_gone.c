#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"

bool pub_follow_is_gone(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_mark *mark = pub_follow_mark_for(state, pub_id, channel);
    return mark != NULL && mark->state == PUB_FOLLOW_MARK_WITHDRAWN;
}

static bool names_same_message(const pub_follow_action *item, const pub_follow_action *change) {
    const core_str_t number = {change->remote_id, change->remote_id_bytes};
    if (item->channel != change->channel || memcmp(item->post_id, change->post_id, EDITORIAL_ID_BYTES) != 0) return false;
    return message_number_same((core_str_t){item->remote_id, item->remote_id_bytes}, number, true);
}

bool pub_follow_message_is_gone(const pub_follow_state *state, const pub_follow_action *change) {
    const uint32_t count = pub_follow_count(state);
    if (change == NULL || change->operation != EDITORIAL_FOLLOW_OP_EDIT) return false;
    if (pub_follow_is_gone(state, change->old_pub_id, change->channel)) return true;
    for (uint32_t index = 0; index < count; index++) {
        const pub_follow_action *item = &state->actions[index];
        if (names_same_message(item, change) && pub_follow_is_gone(state, item->pub_id, item->channel)) return true;
    }
    return false;
}
