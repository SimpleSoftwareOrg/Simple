#include "systems/posting/editorial/post_stand/post_stand.h"

#include <string.h>

#include "systems/posting/editorial/post_stand/src/post_stand_internal.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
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

static bool has_no_newer_text(const posts_entry *entry, const publications_record *message) {
    if (entry->state == EDITORIAL_POST_REJECTED_STATE || entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return true;
    return message != NULL && entry->revision == message->revision;
}

static bool waits_for_approval(const post_stand_source *source, const publications_record *message, const posting_content_approval *found) {
    if (source->entry->state == EDITORIAL_POST_DRAFT) return true;
    return found->approve_again != 0 && (message == NULL || post_stand_may_change(source, message));
}

uint8_t post_stand_text(const post_stand_source *source, const publications_record *message, const posting_content_approval *found) {
    const posts_entry *entry = source->entry;
    if (has_no_newer_text(entry, message)) {
        if (message == NULL) return POST_STEP_TEXT_NONE;
        return source->is_outdated ? POST_STEP_TEXT_OUTDATED : POST_STEP_TEXT_CURRENT;
    }
    if (waits_for_approval(source, message, found)) return POST_STEP_TEXT_DRAFT;
    return post_stand_is_approved(entry) ? POST_STEP_TEXT_APPROVED : POST_STEP_TEXT_STALE;
}

static bool may_still_arrive(const post_stand_source *source) {
    const posting_book_pub *pubs = source->content->pubs;
    if (posting_book_is_being_sent(pubs, source->entry->post_id, 0u)) return true;
    return posting_book_withdrawn_send(pubs, source->entry->post_id, UINT32_MAX);
}

static uint8_t open_state(const post_stand_source *source, const publications_record *record) {
    if (record->state == EDITORIAL_PUB_WAITS_PERSON_STATE && publications_unclear(record)) return POST_STEP_RECORD_LOST;
    if (record->mode != EDITORIAL_MODE_API || record->state == EDITORIAL_PUB_WAITS_PERSON_STATE) return POST_STEP_RECORD_JOB;
    if (record->state == EDITORIAL_PUB_DUE_STATE && !may_still_arrive(source)) return POST_STEP_RECORD_WAITS;
    return POST_STEP_RECORD_OUT;
}

static bool is_open(const publications_record *record) {
    return record->state != EDITORIAL_PUB_LIVE_STATE && record->state != EDITORIAL_PUB_FAILED_STATE;
}

static uint64_t post_stand_text_prefix_of(const uint8_t ident[EDITORIAL_ID_BYTES]) {
    uint64_t prefix = 0;
    memcpy(&prefix, ident, sizeof prefix);
    return prefix;
}

static const publications_record *earlier_call(const post_stand_source *source) {
    const uint64_t post_prefix = post_stand_text_prefix_of(source->entry->post_id);
    for (uint32_t index = 0; index < source->pubs.count; index++) {
        const publications_record *record = pub_follow_list_at(&source->pubs, index);
        if (record == NULL || post_stand_text_prefix_of(record->post_id) != post_prefix) continue;
        if (memcmp(record->post_id, source->entry->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!is_open(record) || record->channel != source->entry->channel) continue;
        if ((open_state(source, record) & (POST_STEP_RECORD_OUT | POST_STEP_RECORD_LOST)) != 0) return record;
    }
    return NULL;
}

static const publications_record *record_named(const post_stand_source *source, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const uint64_t id_prefix = post_stand_text_prefix_of(pub_id);
    for (uint32_t index = 0; index < source->pubs.count; index++) {
        const publications_record *record = pub_follow_list_at(&source->pubs, index);
        if (record == NULL || post_stand_text_prefix_of(record->pub_id) != id_prefix) continue;
        if (memcmp(record->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) return record;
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
    record = record_named(source, pub_id);
    if (record == NULL || pub_follow_mark_for(source->follow, pub_id, entry->channel) != NULL) return NULL;
    return record;
}

static bool is_left_to_a_person(const post_stand_source *source, const publications_record *message) {
    if (message == NULL || !sent_place_channel_can(source->content, message->channel, EDITORIAL_CHAN_CAN_EDIT)) return false;
    return pub_follow_list_is_typed(&source->pubs, message);
}

static bool is_for_a_hand(const post_stand_source *source, const publications_record *record) {
    if (source->entry->state == EDITORIAL_POST_REJECTED_STATE) return false;
    return posting_content_by_hand(source->content, record->channel) && pub_follow_change_refused(source->follow, record->pub_id, record->channel);
}

static uint8_t failed_state(const post_stand_source *source, const publications_record *record, const publications_record *message) {
    const bool is_change = record->due_utc == 0;
    if (record->actor == EDITORIAL_PUB_ACTOR_PERSON) return POST_STEP_RECORD_CLOSED;
    if (is_change && record->http_status != 0) return POST_STEP_RECORD_REFUSED;
    if (is_change) return is_left_to_a_person(source, message) || is_for_a_hand(source, record) ? POST_STEP_RECORD_REFUSED : POST_STEP_RECORD_CLOSED;
    return posting_content_held_why(source->content, record->pub_id) != POSTING_CONTENT_NOT_HELD ? POST_STEP_RECORD_UNSENT : POST_STEP_RECORD_REFUSED;
}

static uint8_t state_of(const post_stand_source *source, const post_stand *stand) {
    const publications_record *record = stand->record;
    const uint8_t state = record->state == EDITORIAL_PUB_FAILED_STATE ? failed_state(source, record, stand->message) : open_state(source, record);
    const bool is_stale = stand->facts.value[POST_STEP_TEXT] == POST_STEP_TEXT_STALE;
    return state == POST_STEP_RECORD_WAITS && is_stale ? POST_STEP_RECORD_CLOSED : state;
}

uint8_t post_stand_record_state(const post_stand_source *source, const post_stand *stand, const posting_content_approval *found) {
    if (stand->record != NULL) return state_of(source, stand);
    if (stand->message == NULL || found->edits_live == 0 || !post_stand_is_approved(source->entry)) return POST_STEP_RECORD_NONE;
    if (source->entry->revision == stand->message->revision) return POST_STEP_RECORD_NONE;
    if (pub_follow_list_is_typed(&source->pubs, stand->message)) return POST_STEP_RECORD_NONE;
    return post_stand_may_change(source, stand->message) ? POST_STEP_RECORD_WAITS : POST_STEP_RECORD_NONE;
}
