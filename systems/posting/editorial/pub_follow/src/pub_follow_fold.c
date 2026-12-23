#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"

_Static_assert(EDITORIAL_FOLLOW_CHANNELS_MAX == EDITORIAL_CHANNELS_MAX, "a follow-up names any channel of the catalog");

static bool pub_follow_nonzero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return true;
    }
    return false;
}

static bool pub_follow_zero(const void *bytes, size_t count) {
    const uint8_t *cursor = bytes;
    if (cursor == NULL) return true;
    for (size_t index = 0; index < count; index++) {
        if (cursor[index] != 0) return false;
    }
    return true;
}

void pub_follow_bump_dropped(pub_follow_state *state) {
    if (state != NULL && state->dropped < UINT32_MAX) state->dropped += 1u;
}

void pub_follow_init(pub_follow_state *state) {
    if (state != NULL) memset(state, 0, sizeof *state);
}

uint32_t pub_follow_find_action_key(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                    uint8_t channel) {
    uint32_t limit = state->action_count <= PUB_FOLLOW_ACTION_CAP ? state->action_count : PUB_FOLLOW_ACTION_CAP;
    for (uint32_t index = 0; index < limit; index++) {
        const pub_follow_action *item = &state->actions[index];
        if (item->channel != channel) continue;
        if (memcmp(item->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) return index;
    }
    return PUB_FOLLOW_ACTION_CAP;
}

uint32_t pub_follow_find_action_old(const pub_follow_state *state, const uint8_t old_pub_id[EDITORIAL_ID_BYTES],
                                    uint8_t channel) {
    uint32_t limit = state->action_count <= PUB_FOLLOW_ACTION_CAP ? state->action_count : PUB_FOLLOW_ACTION_CAP;
    for (uint32_t index = 0; index < limit; index++) {
        const pub_follow_action *item = &state->actions[index];
        if (item->channel != channel || item->operation != CHANNELS_OP_EDIT) continue;
        if (memcmp(item->old_pub_id, old_pub_id, EDITORIAL_ID_BYTES) == 0) return index;
    }
    return PUB_FOLLOW_ACTION_CAP;
}

uint32_t pub_follow_find_mark(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                              uint8_t channel) {
    uint32_t limit = state->mark_count <= PUB_FOLLOW_MARK_CAP ? state->mark_count : PUB_FOLLOW_MARK_CAP;
    for (uint32_t index = 0; index < limit; index++) {
        const pub_follow_mark *item = &state->marks[index];
        if (item->used == 0 || item->channel != channel) continue;
        if (memcmp(item->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) return index;
    }
    return PUB_FOLLOW_MARK_CAP;
}

pub_follow_action *pub_follow_alloc_action(pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                           uint8_t channel) {
    uint32_t index = pub_follow_find_action_key(state, pub_id, channel);
    pub_follow_action *item;
    if (index < PUB_FOLLOW_ACTION_CAP) return &state->actions[index];
    if (state->action_count >= PUB_FOLLOW_ACTION_CAP) {
        pub_follow_bump_dropped(state);
        return NULL;
    }
    index = state->action_count;
    item = &state->actions[index];
    memset(item, 0, sizeof *item);
    memcpy(item->pub_id, pub_id, EDITORIAL_ID_BYTES);
    item->channel = channel;
    state->action_count = index + 1u;
    return item;
}

void pub_follow_set_mark(pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel,
                         pub_follow_mark_value value) {
    uint32_t index = pub_follow_find_mark(state, pub_id, channel);
    pub_follow_mark *item;
    if (index == PUB_FOLLOW_MARK_CAP) {
        if (state->mark_count >= PUB_FOLLOW_MARK_CAP) {
            pub_follow_bump_dropped(state);
            return;
        }
        index = state->mark_count;
        item = &state->marks[index];
        memset(item, 0, sizeof *item);
        memcpy(item->pub_id, pub_id, EDITORIAL_ID_BYTES);
        item->channel = channel;
        item->used = 1u;
        state->mark_count = index + 1u;
    } else {
        item = &state->marks[index];
    }
    item->state = value.state; item->changed_us = value.changed_us;
}

static void store_action_tail(pub_follow_action *item, const editorial_pub_follow_op *event, ev_bytes tail) {
    memset(item->remote_id, 0, sizeof item->remote_id);
    item->remote_id_bytes = event->remote_id_bytes;
    if (event->remote_id_bytes > 0) memcpy(item->remote_id, tail.bytes, event->remote_id_bytes);
}

static uint8_t times_asked_again(const pub_follow_action *item, const editorial_pub_follow_op *event) {
    uint8_t times = item->asked_again;
    if (item->operation != CHANNELS_OP_DELETE || event->operation != EDITORIAL_FOLLOW_OP_DELETE) return 0;
    if (item->status == PUB_FOLLOW_STATUS_FAILED && times < UINT8_MAX) times += 1u;
    return times;
}

void pub_follow_book_on_op(void *state, const ev_head *head, const editorial_pub_follow_op *event, ev_bytes tail) {
    pub_follow_state *book = state;
    pub_follow_action *item;
    if (book == NULL || head == NULL || event == NULL) return;
    if (!editorial_pub_follow_op_valid(event, head->len, tail.bytes, tail.len)) return;
    item = pub_follow_alloc_action(book, event->pub_id, event->channel);
    if (item == NULL) return;
    memcpy(item->old_pub_id, event->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(item->post_id, event->post_id, EDITORIAL_ID_BYTES);
    item->revision = event->revision;
    item->asked_again = times_asked_again(item, event);
    item->operation = event->operation == EDITORIAL_FOLLOW_OP_EDIT ? CHANNELS_OP_EDIT : CHANNELS_OP_DELETE;
    item->status = PUB_FOLLOW_STATUS_PENDING;
    item->reason = 0;
    item->changed_us = head->time_us;
    store_action_tail(item, event, tail);
}

static bool alert_fields_valid(const ev_head *head, const editorial_pub_follow_alert *event) {
    if (head == NULL || event == NULL || head->len != sizeof *event) return false;
    if (event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->reason < EDITORIAL_FOLLOW_ALERT_CHANGED || event->reason > EDITORIAL_FOLLOW_ALERT_MAX) return false;
    if (!pub_follow_zero(event->reserved, sizeof event->reserved)) return false;
    return pub_follow_nonzero(event->pub_id, EDITORIAL_ID_BYTES) &&
           pub_follow_nonzero(event->post_id, EDITORIAL_ID_BYTES);
}

bool pub_follow_ends_deletion(uint8_t reason) {
    return reason == EDITORIAL_FOLLOW_ALERT_PERSON || reason >= EDITORIAL_FOLLOW_ALERT_PLACE_MOVED;
}

static void give_up_deletion(pub_follow_action *item, const ev_head *head, uint8_t reason) {
    if (item->status != PUB_FOLLOW_STATUS_PENDING && item->status != PUB_FOLLOW_STATUS_FAILED) return;
    item->status = PUB_FOLLOW_STATUS_FAILED;
    item->reason = reason;
    item->asked_again = 1u;
    item->changed_us = head->time_us;
}

static void note_change_left_to_person(pub_follow_state *book, const ev_head *head, const editorial_pub_follow_alert *event) {
    uint8_t new_pub_id[EDITORIAL_ID_BYTES];
    pub_follow_action *item;
    if (event->reason != EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED) return;
    if (!publications_key(event->post_id, event->revision, event->channel, new_pub_id)) return;
    if (pub_follow_find_action_key(book, new_pub_id, event->channel) != PUB_FOLLOW_ACTION_CAP) return;
    item = pub_follow_alloc_action(book, new_pub_id, event->channel);
    if (item == NULL) return;
    memcpy(item->old_pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    memcpy(item->post_id, event->post_id, EDITORIAL_ID_BYTES);
    item->revision = event->revision;
    item->operation = CHANNELS_OP_EDIT;
    item->status = PUB_FOLLOW_STATUS_FAILED;
    item->reason = CHANNELS_RESULT_CONTENT_REFUSED;
    item->changed_us = head->time_us;
}

void pub_follow_book_on_alert(void *state, const ev_head *head, const editorial_pub_follow_alert *event) {
    pub_follow_state *book = state;
    pub_follow_action *item;
    if (book == NULL || !alert_fields_valid(head, event)) return;
    note_change_left_to_person(book, head, event);
    item = pub_follow_alloc_action(book, event->pub_id, event->channel);
    if (item == NULL) return;
    if (item->operation == CHANNELS_OP_DELETE && pub_follow_ends_deletion(event->reason)) give_up_deletion(item, head, event->reason);
    if (item->operation != 0) return;
    if (item->operation == 0) memcpy(item->old_pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    memcpy(item->post_id, event->post_id, EDITORIAL_ID_BYTES);
    memcpy(item->event_id, event->event_id, EDITORIAL_ID_BYTES);
    item->revision = event->revision;
    item->status = PUB_FOLLOW_STATUS_MANUAL;
    item->reason = event->reason;
    item->changed_us = head->time_us;
}

static bool closed_fields_valid(const ev_head *head, const editorial_pub_follow_closed *event) {
    if (head == NULL || event == NULL || head->len != sizeof *event) return false;
    if (event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->reason < EDITORIAL_FOLLOW_CLOSED_SUPERSEDED || event->reason > EDITORIAL_FOLLOW_CLOSED_MAX) {
        return false;
    }
    if (!pub_follow_zero(event->reserved, sizeof event->reserved)) return false;
    return pub_follow_nonzero(event->pub_id, EDITORIAL_ID_BYTES) &&
           pub_follow_nonzero(event->post_id, EDITORIAL_ID_BYTES);
}

static uint8_t closed_mark_for(const pub_follow_state *book, const editorial_pub_follow_closed *event) {
    uint32_t key_index;
    if (event->reason == EDITORIAL_FOLLOW_CLOSED_SUPERSEDED) return PUB_FOLLOW_MARK_SUPERSEDED;
    key_index = pub_follow_find_mark(book, event->pub_id, event->channel);
    if (key_index < PUB_FOLLOW_MARK_CAP && book->marks[key_index].state == PUB_FOLLOW_MARK_SUPERSEDED)
        return PUB_FOLLOW_MARK_SUPERSEDED;
    return PUB_FOLLOW_MARK_WITHDRAWN;
}

static void closed_update_action(pub_follow_state *book, const ev_head *head,
                                 const editorial_pub_follow_closed *event) {
    uint32_t key_index = pub_follow_find_action_key(book, event->pub_id, event->channel);
    uint32_t old_index = pub_follow_find_action_old(book, event->pub_id, event->channel);
    if (key_index < PUB_FOLLOW_ACTION_CAP && event->reason == EDITORIAL_FOLLOW_CLOSED_WITHDRAWN &&
        book->actions[key_index].status != PUB_FOLLOW_STATUS_MANUAL) {
        book->actions[key_index].status = PUB_FOLLOW_STATUS_WITHDRAWN;
    }
    if (old_index < PUB_FOLLOW_ACTION_CAP && event->reason == EDITORIAL_FOLLOW_CLOSED_SUPERSEDED)
        book->actions[old_index].changed_us = head->time_us;
}

void pub_follow_book_on_closed(void *state, const ev_head *head, const editorial_pub_follow_closed *event) {
    pub_follow_state *book = state;
    pub_follow_mark_value value;
    if (book == NULL || !closed_fields_valid(head, event)) return;
    value = (pub_follow_mark_value){.changed_us = head->time_us, .state = closed_mark_for(book, event)};
    pub_follow_set_mark(book, event->pub_id, event->channel, value);
    closed_update_action(book, head, event);
}
