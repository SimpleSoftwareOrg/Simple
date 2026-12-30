#include <string.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/channels/chan_picture/src/chan_picture_internal.h"

static chan_picture_row *picture_row(chan_picture_state *state, uint8_t channel) {
    if (channel < 1 || channel > CHANNELS_CHANNELS_MAX) return NULL;
    return &state->rows[channel - 1];
}

static void picture_call_over(chan_picture_row *row, uint8_t is_waiting) {
    row->call = 0;
    row->go_seq = 0;
    row->is_waiting = is_waiting;
}

uint32_t chan_picture_find_call(const chan_picture_state *state, uint32_t call) {
    for (uint32_t index = 0; call != 0 && index < CHANNELS_CHANNELS_MAX; index++) {
        if (state->rows[index].call == call) return index;
    }
    return CHANNELS_CHANNELS_MAX;
}

bool chan_picture_has_waiting(const chan_picture_state *state, uint32_t but) {
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        if (index != but && state->rows[index].is_waiting != 0) return true;
    }
    return false;
}

void chan_picture_state_on_wanted(chan_picture_state *state, const ev_head *head, const channels_picture_wanted *event) {
    chan_picture_row *row = picture_row(state, event->channel);
    if (row == NULL) return;
    chan_sync_picture_on_wanted(&row->ask, head, event);
    row->since_utc = event->since_utc;
    row->index = 0;
    row->count = 0;
    picture_call_over(row, 1);
}

void chan_picture_state_on_said(chan_picture_state *state, const ev_head *head, const channels_picture_said *event) {
    chan_picture_row *row = picture_row(state, event->channel);
    if (row == NULL || memcmp(row->ask.pub_id, event->pub_id, CHANNELS_ID_BYTES) != 0) return;
    chan_sync_picture_on_said(&row->ask, head, event);
    picture_call_over(row, 0);
}

void chan_picture_state_on_want(chan_picture_state *state, const ev_head *head, const outcall_want *event) {
    chan_picture_arg arg;
    chan_picture_row *row;
    (void)head;
    if (event->service != CHANNELS_SERVICE_PICTURE) return;
    memcpy(&arg, event->arg, sizeof arg);
    row = picture_row(state, arg.channel);
    state->next_call = event->call;
    if (row == NULL || row->is_waiting == 0 || memcmp(row->ask.pub_id, arg.pub_id, CHANNELS_ID_BYTES) != 0) return;
    picture_call_over(row, 0);
    row->call = event->call;
    row->count = arg.count;
}

void chan_picture_state_on_go(chan_picture_state *state, const ev_head *head, const outcall_go *event) {
    uint32_t index;
    if (event->service != CHANNELS_SERVICE_PICTURE) return;
    index = chan_picture_find_call(state, event->call);
    if (index < CHANNELS_CHANNELS_MAX) state->rows[index].go_seq = head->seq;
}

void chan_picture_state_on_done(chan_picture_state *state, const ev_head *head, const outcall_done *event) {
    uint32_t index;
    chan_picture_row *row;
    (void)head;
    if (event->service != CHANNELS_SERVICE_PICTURE) return;
    index = chan_picture_find_call(state, event->call);
    if (index == CHANNELS_CHANNELS_MAX) return;
    row = &state->rows[index];
    if (event->done_arg[0] != CHANNELS_PICTURE_SAME || row->index + 1 >= row->count) return;
    row->index += 1;
    picture_call_over(row, 1);
}

void chan_picture_state_on_tick(chan_picture_state *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void chan_picture_state_on_wake(chan_picture_state *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
