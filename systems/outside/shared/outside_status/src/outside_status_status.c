#include "systems/outside/shared/outside_status/src/outside_status_glue.h"
#include "systems/outside/shared/outside_status/src/outside_status_part.h"

static bool icash_live(uint16_t operation) {
    return operation >= ICASH_OP_ITEMS && operation <= ICASH_OP_GROUP_UPDATE;
}

void outside_status_status_on_icash_started(outside_status_status *state, const ev_head *head, const icash_started *event) {
    if (!icash_live(event->operation)) return;
    outside_status_list_page(&state->list, event);
    outside_status_open(&state->adapters[OUTSIDE_STATUS_ICASH], head, event->call);
}

void outside_status_status_on_icash_ended(outside_status_status *state, const ev_head *head, const icash_ended *event) {
    outside_status_verdict verdict;
    outside_status_adapter *adapter = &state->adapters[OUTSIDE_STATUS_ICASH];
    if (!icash_live(event->operation)) return;
    outside_status_judge_icash(event, &verdict);
    if (adapter->call != 0 && adapter->call == event->call) {
        if (outside_status_gone_of(event)) outside_status_count_gone(&state->gone, adapter, head);
        if (outside_status_void_refused_of(event)) outside_status_count_refused(&state->gone);
        if (verdict.succeeded) outside_status_list_read(&state->list, event);
    }
    outside_status_close(adapter, head, event->call, &verdict);
}

void outside_status_status_on_d1_started(outside_status_status *state, const ev_head *head, const d1_started *event) {
    outside_status_open(&state->adapters[OUTSIDE_STATUS_D1], head, event->call);
}

void outside_status_status_on_d1_ended(outside_status_status *state, const ev_head *head, const d1_ended *event) {
    outside_status_verdict verdict;
    outside_status_judge_d1(event, &verdict);
    outside_status_close(&state->adapters[OUTSIDE_STATUS_D1], head, event->call, &verdict);
}

void outside_status_status_on_viva_started(outside_status_status *state, const ev_head *head, const viva_started *event) {
    outside_status_open(&state->adapters[OUTSIDE_STATUS_VIVA], head, event->call);
}

void outside_status_status_on_viva_ended(outside_status_status *state, const ev_head *head, const viva_ended *event) {
    outside_status_verdict verdict;
    outside_status_judge_viva(event, &verdict);
    outside_status_close(&state->adapters[OUTSIDE_STATUS_VIVA], head, event->call, &verdict);
}

void outside_status_status_on_signin_fetch_status(outside_status_status *state, const ev_head *head,
                                                  const signin_fetch_status *event) {
    outside_status_verdict verdict;
    outside_status_adapter *adapter = &state->adapters[OUTSIDE_STATUS_ACCESS];
    if (event->phase == SIGNIN_STARTED) {
        outside_status_open(adapter, head, event->call);
    } else if (event->phase == SIGNIN_ENDED) {
        outside_status_judge_fetch(event, &verdict);
        outside_status_close(adapter, head, event->call, &verdict);
    }
}

void outside_status_status_on_rt_started(outside_status_status *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    outside_status_restart(state);
}
