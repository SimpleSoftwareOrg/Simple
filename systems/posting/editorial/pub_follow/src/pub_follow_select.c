#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

uint8_t pub_follow_event_reason(const ev_view *view, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    if (!posting_content_approval_of(pub_follow_read_content(view), post_id, &found)) return 0;
    if (found.event_why == POSTING_APPROVAL_EVENT_CANCELLED) return EDITORIAL_FOLLOW_ALERT_CANCELLED;
    if (found.event_why == POSTING_APPROVAL_EVENT_GONE) return EDITORIAL_FOLLOW_ALERT_REMOVED;
    return found.event_why == POSTING_APPROVAL_EVENT_MOVED ? EDITORIAL_FOLLOW_ALERT_CHANGED : 0;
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
        action = pub_follow_open_deletion(state, record->pub_id, record->channel);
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

pub_follow_hold pub_follow_deletion_hold(const publications_book *book, const posting_content_state *content,
                                         const publications_record *record) {
    if (pub_follow_number_is_typed(book, record)) return PUB_FOLLOW_HOLD_TYPED;
    if (!sent_place_channel_can(content, record->channel, EDITORIAL_CHAN_CAN_DELETE)) return PUB_FOLLOW_HOLD_CHANNEL;
    return sent_place_holds(&(sent_place_source){.content = content}, record) ? PUB_FOLLOW_HOLD_NONE : PUB_FOLLOW_HOLD_PLACE;
}

pub_follow_hold pub_follow_change_hold(const publications_book *book, const posting_content_state *content,
                                       const publications_record *record) {
    const bool is_typed = pub_follow_number_is_typed(book, record);
    if (record->mode == EDITORIAL_MODE_API && posting_content_by_hand(content, record->channel)) {
        return is_typed ? PUB_FOLLOW_HOLD_TYPED : PUB_FOLLOW_HOLD_HAND;
    }
    if (!sent_place_channel_can(content, record->channel, EDITORIAL_CHAN_CAN_EDIT)) return PUB_FOLLOW_HOLD_CHANNEL;
    if (is_typed) return PUB_FOLLOW_HOLD_TYPED;
    return sent_place_holds(&(sent_place_source){.content = content}, record) ? PUB_FOLLOW_HOLD_NONE : PUB_FOLLOW_HOLD_PLACE;
}

pub_follow_hold pub_follow_send_hold(const publications_book *book, const posting_content_state *content, const publications_record *record) {
    const core_str_t remote = publications_remote_id(book, record);
    if (remote.ptr == NULL || remote.len == 0 || remote.len > EDITORIAL_PUB_FOLLOW_REMOTE_MAX) return PUB_FOLLOW_HOLD_CHANNEL;
    return pub_follow_change_hold(book, content, record);
}

static bool may_be_online(const publications_record *record) {
    return record->state == EDITORIAL_PUB_LIVE_STATE || record->state == EDITORIAL_PUB_IN_FLIGHT_STATE || publications_unclear(record);
}

bool pub_follow_newer_is_out(const pub_follow_state *state, const publications_book *book, const publications_record *old) {
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(book, index);
        if (record == NULL || record->due_utc == 0 || record->revision <= old->revision || record->channel != old->channel) continue;
        if (!may_be_online(record) || memcmp(record->post_id, old->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (pub_follow_mark_for(state, record->pub_id, record->channel) == NULL) return true;
    }
    return false;
}

static bool is_told_as_changed(const pub_follow_action *action) {
    return action != NULL && action->operation == 0 && action->status == PUB_FOLLOW_STATUS_MANUAL &&
           action->reason == EDITORIAL_FOLLOW_ALERT_CHANGED;
}

static const publications_record *numbered_message(const pub_follow_state *state, const publications_book *book,
                                                   const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *record = book == NULL ? NULL : publications_by_id(book, pub_id);
    if (record == NULL || record->state != EDITORIAL_PUB_LIVE_STATE) return NULL;
    if (record->mode != EDITORIAL_MODE_API || record->remote_id_bytes == 0) return NULL;
    return pub_follow_mark_for(state, pub_id, record->channel) == NULL ? record : NULL;
}

const publications_record *pub_follow_left_online(const pub_follow_state *state, const publications_book *book,
                                                  const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *record = numbered_message(state, book, pub_id);
    if (record == NULL) return NULL;
    return is_told_as_changed(pub_follow_action_for(state, pub_id, record->channel)) ? record : NULL;
}

const publications_record *pub_follow_left_withdrawn(const pub_follow_state *state, const publications_book *book,
                                                     const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *record = numbered_message(state, book, pub_id);
    if (record == NULL) return NULL;
    return pub_follow_is_withdrawn(pub_follow_action_for(state, pub_id, record->channel)) ? record : NULL;
}
