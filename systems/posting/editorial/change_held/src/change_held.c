#include "systems/posting/editorial/change_held/change_held.h"

#include <stdbool.h>
#include <stddef.h>

static bool is_disabled(const publications_channel *channels, uint8_t channel) {
    const publications_channel *found = posting_pub_channel_of(channels, channel);
    return found != NULL && found->enabled == 0;
}

change_held_why change_held_by_channel(const change_held_facts *facts, uint8_t channel) {
    if (is_disabled(facts->channels, channel)) return CHANGE_HELD_DISABLED;
    if (facts->alerts == NULL) return CHANGE_HELD_NOT;
    if (posting_alerts_stop_of(facts->alerts, channel) != NULL) return CHANGE_HELD_STOPPED;
    if (posting_alerts_switched_off(facts->alerts, channel)) return CHANGE_HELD_OFF;
    return posting_stops_pause_left_s(&facts->alerts->stops, channel, facts->now_utc) > 0 ? CHANGE_HELD_PAUSED : CHANGE_HELD_NOT;
}

bool change_held_for_a_key(change_held_why why) { return why == CHANGE_HELD_KEY_LOCKED || why == CHANGE_HELD_KEY_AWAY; }

change_held_why change_held_by_key(const change_held_facts *facts, uint8_t channel) {
    const change_held_why why = change_held_by_channel(facts, channel);
    posting_stops_key key;
    if (facts->alerts == NULL || (why != CHANGE_HELD_NOT && why != CHANGE_HELD_PAUSED)) return why;
    key = posting_stops_key_of(&facts->alerts->stops, channel);
    if (key == POSTING_STOPS_KEY_FREE) return why;
    return key == POSTING_STOPS_KEY_LOCKED ? CHANGE_HELD_KEY_LOCKED : CHANGE_HELD_KEY_AWAY;
}

static change_held_why change_waits(const change_held_facts *facts, const change_held_change *change, change_held_why why) {
    const pub_follow_action *action = facts->follow == NULL ? NULL : pub_follow_action_for(facts->follow, change->pub_id, change->channel);
    if (action == NULL || action->operation != change->operation || !pub_follow_waits_to_leave(action)) return CHANGE_HELD_NOT;
    if (why != CHANGE_HELD_NOT) return why;
    return action->status == PUB_FOLLOW_STATUS_IN_FLIGHT && action->reason == PUB_FOLLOW_BACK_FOR_A_PAUSE ? CHANGE_HELD_PAUSED : CHANGE_HELD_NOT;
}

change_held_why change_held_of(const change_held_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel, uint8_t operation) {
    const change_held_change change = {.pub_id = pub_id, .channel = channel, .operation = operation};
    return change_waits(facts, &change, change_held_by_channel(facts, channel));
}

change_held_why change_held_or_locked(const change_held_facts *facts, const change_held_change *change) {
    return change_waits(facts, change, change_held_by_key(facts, change->channel));
}

const char *change_held_words(change_held_why why) {
    static const char *const WORDS[] = {"", "the channel is switched off", "the channel is stopped", "the channel asked for a pause",
                                        "the channel is disabled", "the bot takes no call for this channel now",
                                        "the key of the channel's bot is missing", "the key store is locked", "the key store gives no answer"};
    const size_t index = (size_t)why;
    return index < sizeof WORDS / sizeof WORDS[0] ? WORDS[index] : "";
}
