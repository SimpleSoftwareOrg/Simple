#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"

bool pub_follow_lost_is_moot(const pub_follow_state *state, const publications_record *record) {
    if (!publications_unclear(record)) return false;
    if (pub_follow_is_gone(state, record->pub_id, record->channel)) return true;
    return pub_follow_message_is_gone(state, pub_follow_action_for(state, record->pub_id, record->channel));
}

bool pub_follow_is_unclear(const pub_follow_state *state, const publications_record *record) {
    return publications_unclear(record) && !pub_follow_lost_is_moot(state, record);
}
