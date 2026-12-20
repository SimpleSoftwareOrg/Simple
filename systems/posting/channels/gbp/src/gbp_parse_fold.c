#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_glue.h"

const gbp_parse_book *gbp_find_call(const gbp_parse_state *state, uint64_t go_seq) {
    if (state == NULL || go_seq == 0) return NULL;
    for (size_t idx = 0; idx < GBP_PARSE_CALLS; idx++) {
        if (state->calls[idx].go_seq == go_seq) return &state->calls[idx];
    }
    return NULL;
}

static size_t pick_slot(const gbp_parse_state *state, uint64_t go_seq) {
    size_t oldest = 0;
    for (size_t idx = 0; idx < GBP_PARSE_CALLS; idx++) {
        if (state->calls[idx].go_seq == go_seq) return idx;
        if (state->calls[idx].go_seq == 0) return idx;
        if (state->calls[idx].go_seq < state->calls[oldest].go_seq) oldest = idx;
    }
    return oldest;
}

void gbp_calls_on_outcall_go(void *raw_state, const ev_head *head, const outcall_go *event) {
    gbp_parse_state *state = raw_state;
    channels_call_arg arg;
    size_t slot;
    if (state == NULL || head->seq == 0 || event->service != GBP_SERVICE) return;
    if (event->operation < CHANNELS_OP_SEND || event->operation > CHANNELS_OP_MAX) return;
    memcpy(&arg, event->arg, sizeof arg);
    slot = pick_slot(state, head->seq);
    memset(&state->calls[slot], 0, sizeof state->calls[slot]);
    state->calls[slot].go_seq = head->seq;
    memcpy(state->calls[slot].pub_id, arg.pub_id, CHANNELS_ID_BYTES);
    state->calls[slot].call = event->call;
    state->calls[slot].operation = event->operation;
    state->calls[slot].channel = arg.channel;
    state->calls[slot].call_start_utc = ev_time_known(head) ? head->time_us / 1000000 : 0;
}

void gbp_calls_on_outcall_result(void *raw_state, const ev_head *head, const outcall_result *event) {
    gbp_parse_state *state = raw_state;
    (void)head;
    if (state == NULL || event->go_seq == 0) return;
    for (size_t idx = 0; idx < GBP_PARSE_CALLS; idx++) {
        if (state->calls[idx].go_seq == event->go_seq) state->calls[idx].answered = 1;
    }
}

void gbp_calls_on_outcall_done(void *raw_state, const ev_head *head, const outcall_done *event) {
    gbp_parse_state *state = raw_state;
    (void)head;
    if (state == NULL || event->service != GBP_SERVICE) return;
    for (size_t idx = 0; idx < GBP_PARSE_CALLS; idx++) {
        if (state->calls[idx].call == event->call && state->calls[idx].operation == event->operation) {
            state->calls[idx].answered = 1;
        }
    }
}

void gbp_calls_on_rt_started(void *raw_state, const ev_head *head, const ev_started *event) {
    gbp_parse_state *state = raw_state;
    (void)head;
    (void)event;
    if (state == NULL) return;
    memset(state, 0, sizeof *state);
}
