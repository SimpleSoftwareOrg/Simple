#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

uint32_t pub_follow_count(const pub_follow_state *state) {
    if (state == NULL) return 0u;
    return state->action_count > PUB_FOLLOW_ACTION_CAP ? PUB_FOLLOW_ACTION_CAP : state->action_count;
}

uint32_t pub_follow_mark_count(const pub_follow_state *state) {
    if (state == NULL) return 0u;
    return state->mark_count > PUB_FOLLOW_MARK_CAP ? PUB_FOLLOW_MARK_CAP : state->mark_count;
}

uint32_t pub_follow_dropped(const pub_follow_state *state) {
    return state == NULL ? 0u : state->dropped;
}

const pub_follow_action *pub_follow_action_for(const pub_follow_state *state,
                                               const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    uint32_t index;
    if (state == NULL || pub_id == NULL) return NULL;
    index = pub_follow_find_action_key(state, pub_id, channel);
    return index == PUB_FOLLOW_ACTION_CAP ? NULL : &state->actions[index];
}

const pub_follow_action *pub_follow_action_for_old(const pub_follow_state *state,
                                                   const uint8_t old_pub_id[EDITORIAL_ID_BYTES],
                                                   uint8_t channel) {
    uint32_t index;
    if (state == NULL || old_pub_id == NULL) return NULL;
    index = pub_follow_find_action_old(state, old_pub_id, channel);
    return index == PUB_FOLLOW_ACTION_CAP ? NULL : &state->actions[index];
}

const pub_follow_mark *pub_follow_mark_for(const pub_follow_state *state,
                                           const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    uint32_t index;
    if (state == NULL || pub_id == NULL) return NULL;
    index = pub_follow_find_mark(state, pub_id, channel);
    return index == PUB_FOLLOW_MARK_CAP ? NULL : &state->marks[index];
}

static const pub_follow_action *open_deletion(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                              uint8_t channel) {
    const pub_follow_action *action = pub_follow_action_for(state, pub_id, channel);
    if (action == NULL || action->operation != CHANNELS_OP_DELETE) return NULL;
    return pub_follow_mark_for(state, pub_id, channel) == NULL ? action : NULL;
}

bool pub_follow_deletion_lost(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = open_deletion(state, pub_id, channel);
    return action != NULL && action->status == PUB_FOLLOW_STATUS_UNKNOWN;
}

bool pub_follow_deletion_refused(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = open_deletion(state, pub_id, channel);
    return action != NULL && action->status == PUB_FOLLOW_STATUS_FAILED;
}

bool pub_follow_may_ask_again(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = open_deletion(state, pub_id, channel);
    return action != NULL && action->status == PUB_FOLLOW_STATUS_FAILED && action->asked_again == 0;
}

bool pub_follow_deletion_waits(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = open_deletion(state, pub_id, channel);
    return action != NULL && (action->status == PUB_FOLLOW_STATUS_PENDING || action->status == PUB_FOLLOW_STATUS_IN_FLIGHT);
}

bool pub_follow_change_refused(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = pub_follow_action_for(state, pub_id, channel);
    const pub_follow_action *before;
    if (action == NULL || action->operation != CHANNELS_OP_EDIT) return false;
    if (action->status != PUB_FOLLOW_STATUS_FAILED || action->reason == 0) return false;
    before = pub_follow_action_for(state, action->old_pub_id, channel);
    if (before != NULL && (before->operation == CHANNELS_OP_DELETE || pub_follow_left_to_person(before))) return false;
    return pub_follow_mark_for(state, action->old_pub_id, channel) == NULL;
}

static bool ended_without_success(const pub_follow_action *action) {
    return action->status == PUB_FOLLOW_STATUS_UNKNOWN || action->status == PUB_FOLLOW_STATUS_FAILED ||
           action->status == PUB_FOLLOW_STATUS_MANUAL;
}

bool pub_follow_waits_for_a_person(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_action *action = pub_follow_action_for(state, pub_id, channel);
    if (action == NULL || pub_follow_mark_for(state, pub_id, channel) != NULL) return false;
    if (action->operation == CHANNELS_OP_DELETE) return ended_without_success(action);
    return pub_follow_left_to_person(action);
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
        action = open_deletion(state, record->pub_id, record->channel);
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

static bool is_live_of(const publications_record *record, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE && memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0;
}

static bool is_typed_send(const publications_record *record) {
    return record->due_utc != 0 && record->is_number_typed != 0 && record->remote_id_bytes != 0;
}

static bool is_taken_down(const pub_follow_state *state, const publications_record *record) {
    const pub_follow_mark *mark = pub_follow_mark_for(state, record->pub_id, record->channel);
    return mark != NULL && mark->state == PUB_FOLLOW_MARK_WITHDRAWN;
}

static bool is_answered_since(const publications_book *book, const publications_record *typed, const publications_record *record) {
    const core_str_t number = publications_remote_id(book, record);
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count && number.len != 0; index++) {
        const publications_record *send = publications_at(book, index);
        core_str_t answered;
        if (!is_live_of(send, record->post_id) || send->channel != record->channel || send->is_number_answered == 0) continue;
        if (send->revision <= typed->revision || send->revision >= record->revision) continue;
        answered = publications_remote_id(book, send);
        if (answered.len == number.len && memcmp(answered.ptr, number.ptr, number.len) == 0) return true;
    }
    return false;
}

bool pub_follow_number_is_typed(const pub_follow_state *state, const publications_book *book, const publications_record *record) {
    uint32_t count = publications_count(book);
    if (record->due_utc != 0) return is_typed_send(record);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *send = publications_at(book, index);
        if (!is_live_of(send, record->post_id) || !is_typed_send(send) || is_taken_down(state, send)) continue;
        if (send->channel != record->channel || send->revision >= record->revision) continue;
        if (!is_answered_since(book, send, record)) return true;
    }
    return false;
}

pub_follow_hold pub_follow_deletion_hold(const pub_follow_state *state, const publications_book *book, const posting_content_state *content,
                                         const publications_record *record) {
    if (pub_follow_number_is_typed(state, book, record)) return PUB_FOLLOW_HOLD_TYPED;
    if (!sent_place_channel_can(content, record->channel, EDITORIAL_CHAN_CAN_DELETE)) return PUB_FOLLOW_HOLD_CHANNEL;
    return sent_place_holds(&(sent_place_source){.content = content}, record) ? PUB_FOLLOW_HOLD_NONE : PUB_FOLLOW_HOLD_PLACE;
}

pub_follow_hold pub_follow_change_hold(const pub_follow_state *state, const publications_book *book, const posting_content_state *content,
                                       const publications_record *record) {
    if (!sent_place_channel_can(content, record->channel, EDITORIAL_CHAN_CAN_EDIT)) return PUB_FOLLOW_HOLD_CHANNEL;
    if (pub_follow_number_is_typed(state, book, record)) return PUB_FOLLOW_HOLD_TYPED;
    return sent_place_holds(&(sent_place_source){.content = content}, record) ? PUB_FOLLOW_HOLD_NONE : PUB_FOLLOW_HOLD_PLACE;
}

core_str_t pub_follow_typed_number_of(const pub_follow_state *state, const publications_book *book, const publications_record *record) {
    if (!pub_follow_number_is_typed(state, book, record)) return (core_str_t){NULL, 0};
    return message_number_shown(publications_remote_id(book, record));
}

core_str_t pub_follow_typed_number(const pub_follow_state *state, const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(book, index);
        if (!is_live_of(record, post_id) || pub_follow_mark_for(state, record->pub_id, record->channel) != NULL) continue;
        if (pub_follow_number_is_typed(state, book, record)) return pub_follow_typed_number_of(state, book, record);
    }
    return (core_str_t){NULL, 0};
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

const publications_record *pub_follow_left_online(const pub_follow_state *state, const publications_book *book,
                                                  const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *record = book == NULL ? NULL : publications_by_id(book, pub_id);
    if (record == NULL || record->state != EDITORIAL_PUB_LIVE_STATE) return NULL;
    if (record->mode != EDITORIAL_MODE_API || record->remote_id_bytes == 0) return NULL;
    if (pub_follow_mark_for(state, pub_id, record->channel) != NULL) return NULL;
    return is_told_as_changed(pub_follow_action_for(state, pub_id, record->channel)) ? record : NULL;
}
