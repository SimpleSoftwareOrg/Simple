#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"

enum { PUB_FOLLOW_HTTP_NOT_DONE = 300 };

static bool chan_event_valid(uint8_t channel) {
    return channel >= 1 && channel <= CHANNELS_CHANNELS_MAX;
}

static void take_mark_off(pub_follow_state *state, const pub_follow_action *landed) {
    const uint32_t index = pub_follow_find_mark(state, landed->pub_id, landed->channel);
    if (index < PUB_FOLLOW_MARK_CAP) memset(&state->marks[index], 0, sizeof state->marks[index]);
}

static void finish_edit_success(pub_follow_state *state, pub_follow_action *item, const ev_head *head, core_str_t number) {
    const pub_follow_mark_value value = {.changed_us = head->time_us, .state = PUB_FOLLOW_MARK_SUPERSEDED};
    item->status = PUB_FOLLOW_STATUS_APPLIED;
    if (pub_follow_deletion_waits(state, item->old_pub_id, item->channel)) {
        pub_follow_set_mark(state, item->pub_id, item->channel, value);
        return;
    }
    if (pub_follow_stays_after_all(state, item)) take_mark_off(state, item);
    pub_follow_set_mark(state, item->old_pub_id, item->channel, value);
    pub_follow_point_newer_at(state, item, number);
}

static void reopen_found(pub_follow_state *state, const editorial_pub_live *event) {
    uint32_t index = pub_follow_find_mark(state, event->pub_id, event->channel);
    if (index == PUB_FOLLOW_MARK_CAP || !pub_follow_is_found(state, event)) return;
    memset(&state->marks[index], 0, sizeof state->marks[index]);
}

static void note_seen(pub_follow_state *state, const ev_head *head, const editorial_pub_live *event) {
    const pub_follow_mark_value value = {.changed_us = head->time_us, .state = PUB_FOLLOW_MARK_SEEN};
    if (event->actor != EDITORIAL_PUB_ACTOR_PERSON) return;
    if (pub_follow_mark_for(state, event->pub_id, event->channel) != NULL) return;
    pub_follow_set_mark(state, event->pub_id, event->channel, value);
}

static core_str_t number_in(const editorial_pub_live *event, ev_bytes tail) {
    if (tail.bytes == NULL || tail.len < event->remote_id_bytes) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)tail.bytes, event->remote_id_bytes};
}

void pub_follow_book_on_pub_live(void *state, const ev_head *head, const editorial_pub_live *event, ev_bytes tail) {
    pub_follow_state *book = state;
    uint32_t index;
    if (book == NULL || head == NULL || event == NULL || !chan_event_valid(event->channel)) return;
    reopen_found(book, event);
    note_seen(book, head, event);
    index = pub_follow_find_action_key(book, event->pub_id, event->channel);
    if (index == PUB_FOLLOW_ACTION_CAP) return;
    if (book->actions[index].operation != CHANNELS_OP_EDIT) return;
    finish_edit_success(book, &book->actions[index], head, number_in(event, tail));
}

void pub_follow_book_on_pub_failed(void *state, const ev_head *head, const editorial_pub_failed *event) {
    pub_follow_state *book = state;
    uint32_t index;
    if (book == NULL || head == NULL || event == NULL || !chan_event_valid(event->channel)) return;
    index = pub_follow_find_action_key(book, event->pub_id, event->channel);
    if (index == PUB_FOLLOW_ACTION_CAP || book->actions[index].operation != CHANNELS_OP_EDIT) return;
    book->actions[index].status = PUB_FOLLOW_STATUS_FAILED;
    book->actions[index].reason = event->outcome;
    book->actions[index].changed_us = head->time_us;
}

void pub_follow_book_on_pub_unknown(void *state, const ev_head *head, const editorial_pub_unknown *event) {
    pub_follow_state *book = state;
    uint32_t index;
    if (book == NULL || head == NULL || event == NULL || !chan_event_valid(event->channel)) return;
    index = pub_follow_find_action_key(book, event->pub_id, event->channel);
    if (index == PUB_FOLLOW_ACTION_CAP || book->actions[index].operation != CHANNELS_OP_EDIT) return;
    book->actions[index].status = PUB_FOLLOW_STATUS_UNKNOWN;
    book->actions[index].reason = event->reason;
    book->actions[index].changed_us = head->time_us;
}

static void note_started(pub_follow_action *item, const ev_head *head) {
    if (item->status == PUB_FOLLOW_STATUS_PENDING) {
        item->status = PUB_FOLLOW_STATUS_IN_FLIGHT;
        item->changed_us = head->time_us;
    }
    if (item->status == PUB_FOLLOW_STATUS_IN_FLIGHT) item->reason = 0;
}

void pub_follow_book_on_chan_started(void *state, const ev_head *head, const channels_started *event) {
    pub_follow_state *book = state;
    uint32_t index;
    if (book == NULL || head == NULL || event == NULL || !chan_event_valid(event->channel)) return;
    if (event->operation != CHANNELS_OP_EDIT && event->operation != CHANNELS_OP_DELETE) return;
    index = pub_follow_find_action_key(book, event->pub_id, event->channel);
    if (index == PUB_FOLLOW_ACTION_CAP) return;
    if (book->actions[index].operation == event->operation) note_started(&book->actions[index], head);
}

static void finish_ended_success(pub_follow_state *book, uint32_t index, const ev_head *head) {
    pub_follow_action *item = &book->actions[index];
    if (item->operation == CHANNELS_OP_DELETE) {
        pub_follow_mark_value value = {.changed_us = head->time_us, .state = PUB_FOLLOW_MARK_WITHDRAWN};
        item->status = PUB_FOLLOW_STATUS_WITHDRAWN;
        pub_follow_set_mark(book, item->pub_id, item->channel, value);
    } else {
        finish_edit_success(book, item, head, (core_str_t){NULL, 0});
    }
    item->changed_us = head->time_us;
}

bool pub_follow_missed_but_seen(const pub_follow_state *state, const channels_ended *event) {
    if (event->operation != CHANNELS_OP_DELETE || event->result != CHANNELS_RESULT_LIVE) return false;
    return event->http_status >= PUB_FOLLOW_HTTP_NOT_DONE && pub_follow_seen_by_person(state, event->pub_id, event->channel);
}

static void leave_seen_there(pub_follow_action *item, const ev_head *head) {
    item->status = PUB_FOLLOW_STATUS_FAILED;
    item->reason = EDITORIAL_FOLLOW_ALERT_PERSON;
    item->asked_again = 1u;
    item->changed_us = head->time_us;
}

bool pub_follow_is_settled(const pub_follow_action *action) {
    if (action->operation != CHANNELS_OP_DELETE) return false;
    if (action->status == PUB_FOLLOW_STATUS_WITHDRAWN) return true;
    return action->status == PUB_FOLLOW_STATUS_FAILED && pub_follow_ends_deletion(action->reason);
}

static bool goes_again(uint8_t result) {
    return result == CHANNELS_RESULT_RETRY || result == CHANNELS_RESULT_RATE_LIMITED || result == CHANNELS_RESULT_QUEUE_BUSY ||
           result == CHANNELS_RESULT_AUTH_REFUSED;
}

static void apply_ended_result(pub_follow_state *book, uint32_t index, const ev_head *head,
                              const channels_ended *event) {
    pub_follow_action *item = &book->actions[index];
    if (pub_follow_missed_but_seen(book, event)) { leave_seen_there(item, head); return; }
    if (event->result == CHANNELS_RESULT_LIVE) { finish_ended_success(book, index, head); return; }
    if (event->result == CHANNELS_RESULT_CONTENT_REFUSED && !pub_follow_is_settled(item)) {
        item->status = PUB_FOLLOW_STATUS_FAILED;
        item->reason = event->result;
        item->changed_us = head->time_us;
    } else if (event->result == CHANNELS_RESULT_UNKNOWN) {
        item->status = PUB_FOLLOW_STATUS_UNKNOWN;
        item->reason = event->reason;
        item->changed_us = head->time_us;
    } else if (goes_again(event->result) && item->status == PUB_FOLLOW_STATUS_IN_FLIGHT) {
        item->reason = event->result == CHANNELS_RESULT_RATE_LIMITED ? PUB_FOLLOW_BACK_FOR_A_PAUSE : PUB_FOLLOW_BACK;
    }
}

void pub_follow_book_on_chan_ended(void *state, const ev_head *head, const channels_ended *event) {
    pub_follow_state *book = state;
    uint32_t index;
    if (book == NULL || head == NULL || event == NULL || !chan_event_valid(event->channel)) return;
    if (event->operation != CHANNELS_OP_EDIT && event->operation != CHANNELS_OP_DELETE) return;
    index = pub_follow_find_action_key(book, event->pub_id, event->channel);
    if (index == PUB_FOLLOW_ACTION_CAP || book->actions[index].operation != event->operation) return;
    apply_ended_result(book, index, head, event);
}

static bool fold_tailed_op(pub_follow_state *state, const ev_head *head, const unsigned char *raw) {
    editorial_pub_follow_op event;
    ev_bytes tail;
    uint32_t fixed = sizeof event;
    if (head->len < fixed) return false;
    memcpy(&event, raw, sizeof event);
    tail = (ev_bytes){.bytes = raw + fixed, .len = head->len - fixed};
    pub_follow_book_on_op(state, head, &event, tail);
    return true;
}

static bool fold_fixed_event(pub_follow_state *state, const ev_head *head, const unsigned char *raw) {
    if (head->kind == EDITORIAL_PUB_FOLLOW_ALERT && head->len == sizeof(editorial_pub_follow_alert)) {
        editorial_pub_follow_alert event;
        memcpy(&event, raw, sizeof event);
        pub_follow_book_on_alert(state, head, &event);
        return true;
    }
    if (head->kind == EDITORIAL_PUB_FOLLOW_CLOSED && head->len == sizeof(editorial_pub_follow_closed)) {
        editorial_pub_follow_closed event;
        memcpy(&event, raw, sizeof event);
        pub_follow_book_on_closed(state, head, &event);
        return true;
    }
    return false;
}

static bool fold_tailed_other(pub_follow_state *state, const ev_head *head, const unsigned char *raw) {
    if (head->kind == EDITORIAL_PUB_LIVE && head->len >= sizeof(editorial_pub_live)) {
        editorial_pub_live event; memcpy(&event, raw, sizeof event);
        uint32_t fixed = sizeof event;
        pub_follow_book_on_pub_live(state, head, &event, (ev_bytes){.bytes = raw + fixed, .len = head->len - fixed});
        return true;
    }
    if (head->kind == EDITORIAL_PUB_FAILED && head->len >= sizeof(editorial_pub_failed)) {
        editorial_pub_failed event; memcpy(&event, raw, sizeof event);
        pub_follow_book_on_pub_failed(state, head, &event);
        return true;
    }
    if (head->kind == EDITORIAL_PUB_UNKNOWN && head->len == sizeof(editorial_pub_unknown)) {
        editorial_pub_unknown event; memcpy(&event, raw, sizeof event);
        pub_follow_book_on_pub_unknown(state, head, &event);
        return true;
    }
    return false;
}

static bool fold_channel_event(pub_follow_state *state, const ev_head *head, const unsigned char *raw) {
    if (head->kind == CHANNELS_STARTED &&
        head->len == sizeof(channels_started)) {
        channels_started event;
        memcpy(&event, raw, sizeof event);
        pub_follow_book_on_chan_started(state, head, &event);
        return true;
    }
    if (head->kind == CHANNELS_ENDED &&
        head->len >= CHANNELS_ENDED_BYTES) {
        channels_ended event;
        memcpy(&event, raw, sizeof event);
        pub_follow_book_on_chan_ended(state, head, &event);
        return true;
    }
    return false;
}

bool pub_follow_fold(pub_follow_state *state, const ev_head *head, const void *payload) {
    const unsigned char *raw = payload;
    if (state == NULL || head == NULL || (head->len > 0 && raw == NULL)) return false;
    if (head->kind == EDITORIAL_PUB_FOLLOW_OP) return fold_tailed_op(state, head, raw);
    if (fold_fixed_event(state, head, raw)) return true;
    if (fold_tailed_other(state, head, raw)) return true;
    return fold_channel_event(state, head, raw);
}
