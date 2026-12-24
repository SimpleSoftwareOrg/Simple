#include "systems/posting/editorial/post_stand/post_stand.h"

#include <string.h>

#include "systems/posting/editorial/post_stand/src/post_stand_internal.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

bool post_stand_is_approved(const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

bool post_stand_is_cancelled(const posting_content_approval *found) {
    return found->event_why == POSTING_APPROVAL_EVENT_CANCELLED || found->event_why == POSTING_APPROVAL_EVENT_GONE;
}

uint8_t post_stand_event(const post_stand_source *source, const posting_content_approval *found) {
    if (post_stand_is_cancelled(found)) return POST_STEP_EVENT_CANCELLED;
    if (source->phase == POSTING_PHASE_OVER) return POST_STEP_EVENT_OVER;
    if (found->event_why == POSTING_APPROVAL_EVENT_OVER) return POST_STEP_EVENT_COMPLETED;
    if (found->event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC) return POST_STEP_EVENT_HIDDEN;
    return source->phase == POSTING_PHASE_BEGUN ? POST_STEP_EVENT_BEGUN : POST_STEP_EVENT_AHEAD;
}

uint8_t post_stand_text(const post_stand_source *source, const publications_record *message, const posting_content_approval *found) {
    const posts_entry *entry = source->entry;
    const bool is_over = entry->state == EDITORIAL_POST_REJECTED_STATE || entry->state == EDITORIAL_POST_WITHDRAWN_STATE;
    if (is_over && message == NULL) return POST_STEP_TEXT_NONE;
    if (is_over || (message != NULL && entry->revision == message->revision)) return source->is_outdated ? POST_STEP_TEXT_OUTDATED : POST_STEP_TEXT_CURRENT;
    if (entry->state == EDITORIAL_POST_DRAFT || found->approve_again != 0) return POST_STEP_TEXT_DRAFT;
    return post_stand_is_approved(entry) ? POST_STEP_TEXT_APPROVED : POST_STEP_TEXT_STALE;
}

static bool has_a_call_out(const post_stand_source *source, const publications_record *record) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &source->facts.content->pubs[slot];
        if (pub->used == 0 || memcmp(pub->pub_id, record->pub_id, POSTING_BOOK_ID_BYTES) != 0) continue;
        return pub->sent.is_under_way != 0;
    }
    return false;
}

static uint8_t open_state(const post_stand_source *source, const publications_record *record) {
    if (record->state == EDITORIAL_PUB_WAITS_PERSON_STATE && publications_unclear(record)) return POST_STEP_RECORD_LOST;
    if (record->mode != EDITORIAL_MODE_API || record->state == EDITORIAL_PUB_WAITS_PERSON_STATE) return POST_STEP_RECORD_JOB;
    if (record->state == EDITORIAL_PUB_DUE_STATE && !has_a_call_out(source, record)) return POST_STEP_RECORD_WAITS;
    return POST_STEP_RECORD_OUT;
}

static bool is_open(const publications_record *record) {
    return record->state != EDITORIAL_PUB_LIVE_STATE && record->state != EDITORIAL_PUB_FAILED_STATE;
}

static const publications_record *earlier_call(const post_stand_source *source) {
    const uint32_t count = publications_count(source->facts.pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(source->facts.pubs, index);
        if (record == NULL || !is_open(record) || record->channel != source->entry->channel) continue;
        if (memcmp(record->post_id, source->entry->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if ((open_state(source, record) & (POST_STEP_RECORD_OUT | POST_STEP_RECORD_LOST)) != 0) return record;
    }
    return NULL;
}

const publications_record *post_stand_record(const post_stand_source *source, const publications_record *message) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry = source->entry;
    const publications_record *record = earlier_call(source);
    if (record != NULL) return record;
    if (message != NULL && entry->revision == message->revision) return NULL;
    if (!publications_key(entry->post_id, entry->revision, entry->channel, pub_id)) return NULL;
    record = publications_by_id(source->facts.pubs, pub_id);
    if (record == NULL || pub_follow_mark_for(source->facts.follow, pub_id, entry->channel) != NULL) return NULL;
    return record;
}

static bool is_left_to_a_person(const post_stand_source *source, const publications_record *message) {
    return message != NULL && pub_follow_change_hold(source->facts.pubs, source->facts.content, message) == PUB_FOLLOW_HOLD_TYPED;
}

static uint8_t failed_state(const post_stand_source *source, const publications_record *record, const publications_record *message) {
    const bool is_change = record->due_utc == 0;
    if (record->actor == EDITORIAL_PUB_ACTOR_PERSON) return POST_STEP_RECORD_CLOSED;
    if (is_change && record->http_status == 0) return is_left_to_a_person(source, message) ? POST_STEP_RECORD_REFUSED : POST_STEP_RECORD_CLOSED;
    if (is_change) return POST_STEP_RECORD_REFUSED;
    return posting_content_held_why(source->facts.content, record->pub_id) != POSTING_CONTENT_NOT_HELD ? POST_STEP_RECORD_UNSENT : POST_STEP_RECORD_REFUSED;
}

uint8_t post_stand_record_state(const post_stand_source *source, const post_stand *stand, const posting_content_approval *found) {
    const publications_record *record = stand->record;
    if (record != NULL) return record->state == EDITORIAL_PUB_FAILED_STATE ? failed_state(source, record, stand->message) : open_state(source, record);
    if (stand->message == NULL || found->edits_live == 0 || !post_stand_is_approved(source->entry)) return POST_STEP_RECORD_NONE;
    if (source->entry->revision == stand->message->revision) return POST_STEP_RECORD_NONE;
    return pub_follow_change_hold(source->facts.pubs, source->facts.content, stand->message) == PUB_FOLLOW_HOLD_NONE ? POST_STEP_RECORD_WAITS
                                                                                                                       : POST_STEP_RECORD_NONE;
}
