#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"

static bool is_closed(const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_WITHDRAWN_STATE || entry->state == EDITORIAL_POST_REJECTED_STATE;
}

static bool wants_asking(const pub_follow_facts *facts, const posts_entry *entry, const publications_record *record) {
    if (is_closed(entry)) return pub_follow_may_ask_again(facts->follow, record->pub_id, record->channel);
    return pub_follow_deletion_refused(facts->follow, record->pub_id, record->channel);
}

static pub_follow_hold hold_of(const pub_follow_facts *facts, const publications_record *record) {
    return pub_follow_deletion_hold(facts->pubs, facts->content, record);
}

static uint32_t step_of_waiting(const pub_follow_facts *facts, const publications_record *record) {
    static const uint8_t STEPS[] = {PUB_FOLLOW_STEP_WAITS, PUB_FOLLOW_STEP_TYPED, PUB_FOLLOW_STEP_LEFT, PUB_FOLLOW_STEP_MOVED};
    const pub_follow_action *action = pub_follow_action_for(facts->follow, record->pub_id, record->channel);
    return action->status == PUB_FOLLOW_STATUS_IN_FLIGHT ? PUB_FOLLOW_STEP_WAITS : STEPS[hold_of(facts, record)];
}

uint32_t pub_follow_step_of(const pub_follow_facts *facts, const posts_entry *entry, const publications_record *record) {
    static const uint8_t STEPS[] = {PUB_FOLLOW_STEP_ASK, PUB_FOLLOW_STEP_TYPED, PUB_FOLLOW_STEP_LEAVE, PUB_FOLLOW_STEP_MOVED};
    if (!pub_follow_left_of_post(record, entry)) return PUB_FOLLOW_STEP_LEAVE;
    if (pub_follow_deletion_waits(facts->follow, record->pub_id, record->channel)) return step_of_waiting(facts, record);
    if (wants_asking(facts, entry, record) && hold_of(facts, record) != PUB_FOLLOW_HOLD_CHANNEL) return STEPS[hold_of(facts, record)];
    return PUB_FOLLOW_STEP_LEAVE;
}
