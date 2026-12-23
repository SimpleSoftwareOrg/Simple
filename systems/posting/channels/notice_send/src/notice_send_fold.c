#include <string.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/channels/notice_send/src/notice_send_internal.h"

bool notice_send_chat_valid(int64_t chat_id) {
    return editorial_notices_chat_valid(chat_id);
}

void notice_send_state_on_notices_set(notice_send_state *state, const ev_head *head, const editorial_notices_set *event) {
    uint8_t was_on = state->chat_id == event->chat_id ? state->enabled : 0u;
    (void)head;
    if (state->chat_id != event->chat_id || (event->enabled == 1u && was_on == 0u)) {
        state->is_waiting = 0u;
        state->is_out = 0u;
    }
    state->chat_id = event->chat_id;
    state->enabled = event->enabled == 1u ? 1u : 0u;
}

void notice_send_state_on_notice_wanted(notice_send_state *state, const ev_head *head, const editorial_notice_wanted *event,
                                        ev_bytes tail) {
    state->number = event->number;
    state->wanted_us = head->time_us;
    state->go_seq = 0u;
    state->is_waiting = 1u;
    state->is_out = 1u;
    state->is_first = event->is_first;
    state->text_bytes = 0u;
    memset(state->text, 0, sizeof state->text);
    if (event->text_bytes != tail.len || tail.len > sizeof state->text) return;
    memcpy(state->text, tail.bytes, tail.len);
    state->text_bytes = event->text_bytes;
}

void notice_send_state_on_outcall_go(notice_send_state *state, const ev_head *head, const outcall_go *event) {
    notice_send_arg arg;
    if (event->service != CHANNELS_SERVICE_NOTICE || event->operation != CHANNELS_OP_NOTICE) return;
    memcpy(&arg, event->arg, sizeof arg);
    state->go_seq = head->seq;
    state->go_chat_id = arg.chat_id;
}

void notice_send_state_on_outcall_want(notice_send_state *state, const ev_head *head, const outcall_want *event) {
    (void)head;
    if (event->service == CHANNELS_SERVICE_NOTICE && event->operation == CHANNELS_OP_NOTICE) state->is_waiting = 0u;
}

void notice_send_state_on_notice_ended(notice_send_state *state, const ev_head *head, const channels_notice_ended *event) {
    (void)head;
    if (event->number != state->number) return;
    state->is_waiting = 0u;
    state->is_out = 0u;
    if (event->stopped != 0u) state->enabled = 0u;
}

void notice_send_state_on_clock_tick(notice_send_state *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0u;
}

void notice_send_state_on_clock_wake(notice_send_state *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
