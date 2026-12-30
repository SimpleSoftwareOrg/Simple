#include <string.h>

#include "systems/posting/editorial/pub_follow/pub_follow.h"

static bool newer_is_out(const pub_follow_left *item) {
    return pub_follow_newer_is_out(item->facts.follow, item->facts.pubs, item->record);
}

bool pub_follow_left_beside_new(const pub_follow_left *item) {
    const uint8_t *pub_id = item->record->pub_id;
    if (!newer_is_out(item)) return false;
    return pub_follow_left_online(item->facts.follow, item->facts.pubs, pub_id) != NULL ||
           pub_follow_left_withdrawn(item->facts.follow, item->facts.pubs, pub_id) != NULL;
}

bool pub_follow_left_needs_word(const pub_follow_facts *facts, const publications_record *record) {
    if (record->state != EDITORIAL_PUB_LIVE_STATE) return false;
    if (pub_follow_mark_for(facts->follow, record->pub_id, record->channel) != NULL) return false;
    return !pub_follow_deletion_waits(facts->follow, record->pub_id, record->channel);
}

static bool is_not_wanted(const pub_follow_left *item) {
    posting_content_approval found;
    if (pub_follow_withdrawal_stands(item->facts.follow, item->record->pub_id, item->record->channel)) return true;
    if (!posting_content_approval_of(item->facts.content, item->record->post_id, &found)) return false;
    return found.older_live >= POSTING_CONTENT_LIVE_KEPT && found.edits_live == 0;
}

bool pub_follow_left_by_word(const pub_follow_left *item) {
    const publications_record *record = item->record;
    if (!pub_follow_left_needs_word(&item->facts, record)) return false;
    if (item->entry != NULL && item->entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return true;
    if (pub_follow_waits_for_a_person(item->facts.follow, record->pub_id, record->channel)) return true;
    return is_not_wanted(item);
}

bool pub_follow_left_to_the_hand(const pub_follow_left *item) {
    const publications_record *record = item->record;
    if (pub_follow_left_by_word(item)) return true;
    if (record->state != EDITORIAL_PUB_LIVE_STATE) return false;
    if (!pub_follow_waits_for_a_person(item->facts.follow, record->pub_id, record->channel)) return false;
    return record->remote_id_bytes != 0 || newer_is_out(item);
}

static bool is_approved(const posts_entry *entry) {
    return entry != NULL && (entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE);
}

static bool may_be_corrected(const posts_entry *entry) {
    return is_approved(entry) || (entry != NULL && entry->state == EDITORIAL_POST_STALE_STATE);
}

bool pub_follow_left_unchanged(const pub_follow_left *item) {
    const publications_record *record = item->record;
    if (record->state != EDITORIAL_PUB_FAILED_STATE || record->due_utc != 0) return false;
    if (!may_be_corrected(item->entry) || item->entry->revision != record->revision) return false;
    return pub_follow_change_refused(item->facts.follow, record->pub_id, record->channel);
}

bool pub_follow_left_unsent(const pub_follow_left *item) {
    const publications_record *record = item->record;
    if (!posting_pub_is_unsent(record) || !posting_content_by_hand(item->facts.content, record->channel)) return false;
    return is_approved(item->entry) && item->entry->revision == record->revision;
}

bool pub_follow_left_unnumbered(const pub_follow_left *item) {
    const publications_record *record = item->record;
    if (record->state != EDITORIAL_PUB_LIVE_STATE || record->mode != EDITORIAL_MODE_API || record->remote_id_bytes != 0) return false;
    return pub_follow_mark_for(item->facts.follow, record->pub_id, record->channel) == NULL;
}

static bool is_for_a_change(const pub_follow_left *item) {
    posting_content_approval found;
    return posting_content_approval_of(item->facts.content, item->record->post_id, &found) && found.edits_live != 0;
}

static bool holds_a_new_text(const pub_follow_left *item) {
    if (item->entry == NULL || item->entry->revision == item->record->revision) return false;
    if (is_approved(item->entry)) return !is_for_a_change(item);
    return item->entry->state == EDITORIAL_POST_DRAFT || item->entry->state == EDITORIAL_POST_STALE_STATE;
}

static bool was_handed_over(const pub_follow_left *item) {
    const publications_record *old = item->record;
    for (uint32_t index = publications_next_of(item->facts.pubs, old->post_id, 0u); index < PUBLICATIONS_CAP;
         index = publications_next_of(item->facts.pubs, old->post_id, index + 1u)) {
        const publications_record *newer = publications_at(item->facts.pubs, index);
        if (newer == NULL || newer->channel != old->channel || newer->revision <= old->revision) continue;
        if (memcmp(newer->post_id, old->post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static bool is_out_of_reach(pub_follow_hold hold) {
    return hold == PUB_FOLLOW_HOLD_CHANNEL || hold == PUB_FOLLOW_HOLD_PLACE;
}

bool pub_follow_left_only_a_hand(const pub_follow_left *item) {
    const publications_record *record = item->record;
    if (record->state != EDITORIAL_PUB_LIVE_STATE || record->mode != EDITORIAL_MODE_API || !holds_a_new_text(item)) return false;
    if (!is_out_of_reach(pub_follow_change_hold(item->facts.pubs, item->facts.content, record))) return false;
    if (!is_out_of_reach(pub_follow_deletion_hold(item->facts.pubs, item->facts.content, record))) return false;
    return pub_follow_left_not_asked(&item->facts, record) && !was_handed_over(item);
}

bool pub_follow_left_takes_word(const pub_follow_left *item) {
    return pub_follow_left_by_word(item) || pub_follow_left_spares_new(item) || pub_follow_left_only_a_hand(item);
}

bool pub_follow_left_spares_new(const pub_follow_left *item) {
    const posts_wish wish = posts_wish_beside(item->entry, item->record->revision);
    return is_approved(item->entry) || wish == POSTS_WISH_NEWER || newer_is_out(item);
}

bool pub_follow_left_of_post(const publications_record *record, const posts_entry *entry) {
    return record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE &&
           memcmp(record->post_id, entry->post_id, EDITORIAL_ID_BYTES) == 0;
}

bool pub_follow_left_not_asked(const pub_follow_facts *facts, const publications_record *record) {
    const pub_follow_action *action = pub_follow_action_for(facts->follow, record->pub_id, record->channel);
    if (pub_follow_mark_for(facts->follow, record->pub_id, record->channel) != NULL) return false;
    return action == NULL || action->operation != EDITORIAL_FOLLOW_OP_DELETE;
}

bool pub_follow_left_is_asked(const pub_follow_facts *facts, const publications_record *record, const posts_entry *entry) {
    if (record->state != EDITORIAL_PUB_LIVE_STATE || record->remote_id_bytes == 0 || !pub_follow_left_of_post(record, entry)) return false;
    return pub_follow_left_not_asked(facts, record) && pub_follow_deletion_hold(facts->pubs, facts->content, record) == PUB_FOLLOW_HOLD_NONE;
}

uint8_t pub_follow_left_deletion(const pub_follow_facts *facts, const posts_entry *entry) {
    uint8_t left = PUB_FOLLOW_TAKEN_NOT;
    uint32_t index = facts->follow == NULL ? PUBLICATIONS_CAP : publications_next_of(facts->pubs, entry->post_id, 0u);
    for (; index < PUBLICATIONS_CAP; index = publications_next_of(facts->pubs, entry->post_id, index + 1u)) {
        const publications_record *record = publications_at(facts->pubs, index);
        if (!pub_follow_left_of_post(record, entry)) continue;
        if (pub_follow_withdrawal_stands(facts->follow, record->pub_id, record->channel)) left |= PUB_FOLLOW_TAKEN_NEVER;
        if (pub_follow_deletion_waits(facts->follow, record->pub_id, record->channel)) left |= PUB_FOLLOW_TAKEN_SOON;
        if (pub_follow_deletion_refused(facts->follow, record->pub_id, record->channel)) left |= PUB_FOLLOW_TAKEN_REFUSED;
        if (pub_follow_deletion_lost(facts->follow, record->pub_id, record->channel)) left |= PUB_FOLLOW_TAKEN_UNKNOWN;
    }
    return left;
}
