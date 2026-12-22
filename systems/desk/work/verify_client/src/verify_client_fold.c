#include <string.h>

#include "systems/desk/work/verify_client/src/verify_client_internal.h"

static uint32_t verify_client_add_sat(uint32_t base, uint32_t delta) {
    if (UINT32_MAX - base < delta) return UINT32_MAX;
    return base + delta;
}

static bool verify_client_reserved_zero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        if (bytes[index] != 0u) return false;
    }
    return true;
}

uint32_t verify_client_timeout_limit(const verify_client_state *state) {
    if (state == NULL || state->timeout_set == 0u) return VERIFY_CLIENT_TIMEOUT_DEFAULT;
    if (state->timeout_ticks < VERIFY_CLIENT_TIMEOUT_MIN || state->timeout_ticks > VERIFY_CLIENT_TIMEOUT_MAX) {
        return VERIFY_CLIENT_TIMEOUT_DEFAULT;
    }
    return state->timeout_ticks;
}

static uint32_t verify_client_tick_delta(const verify_client_item *item, const clock_tick *event) {
    if (item->wait_fresh != 0u) return 1u;
    return event->missed == UINT32_MAX ? UINT32_MAX : event->missed + 1u;
}

bool verify_client_tick_expires(const verify_client_state *state, const verify_client_item *item,
                                const clock_tick *event) {
    uint32_t limit = verify_client_timeout_limit(state);
    uint32_t next;
    if (item->expired != 0u) return true;
    next = verify_client_add_sat(item->wait_ticks, verify_client_tick_delta(item, event));
    return next >= limit;
}

bool verify_client_asked_ok(const work_verify_asked *event) {
    if (event->question_code < WORK_QID_SESSION_ALIVE || event->question_code > WORK_QID_MAX) return false;
    if (event->step_index > WORK_STEP_INDEX_MAX) return false;
    return verify_client_reserved_zero(event->reserved, sizeof event->reserved);
}

bool verify_client_preview_ok(const work_preview_asked *event) {
    if (event->question_code < WORK_QID_SESSION_ALIVE || event->question_code > WORK_QID_MAX) return false;
    if (event->field_code < WORK_FIELD_TITLE || event->field_code > WORK_FIELD_MAX) return false;
    if (event->step_index > WORK_STEP_INDEX_MAX) return false;
    return verify_client_reserved_zero(event->reserved, sizeof event->reserved);
}

uint16_t verify_client_slot_free(const verify_client_state *state) {
    for (uint16_t index = 0u; index < VERIFY_CLIENT_QUEUE; index++) {
        if (state->items[index].used == 0u) return index;
    }
    return VERIFY_CLIENT_QUEUE;
}

uint16_t verify_client_slot_unassigned(const verify_client_state *state) {
    for (uint16_t index = 0u; index < VERIFY_CLIENT_QUEUE; index++) {
        if (state->items[index].used != 0u && state->items[index].call == 0u) return index;
    }
    return VERIFY_CLIENT_QUEUE;
}

uint16_t verify_client_slot_call(const verify_client_state *state, uint32_t call) {
    if (call == 0u) return VERIFY_CLIENT_QUEUE;
    for (uint16_t index = 0u; index < VERIFY_CLIENT_QUEUE; index++) {
        const verify_client_item *item = &state->items[index];
        if (item->used != 0u && item->call == call) return index;
    }
    return VERIFY_CLIENT_QUEUE;
}

uint16_t verify_client_slot_go(const verify_client_state *state, uint64_t go_seq) {
    if (go_seq == 0u) return VERIFY_CLIENT_QUEUE;
    for (uint16_t index = 0u; index < VERIFY_CLIENT_QUEUE; index++) {
        const verify_client_item *item = &state->items[index];
        if (item->used != 0u && item->answered == 0u && item->go_seq == go_seq) return index;
    }
    return VERIFY_CLIENT_QUEUE;
}

static void verify_client_item_tick(verify_client_item *item, uint32_t limit, const clock_tick *event) {
    if (item->used == 0u || item->answered != 0u || item->expired != 0u) return;
    item->wait_ticks = verify_client_add_sat(item->wait_ticks, verify_client_tick_delta(item, event));
    item->wait_fresh = 0u;
    if (item->wait_ticks >= limit) item->expired = 1u;
}

void verify_client_item_from_asked(verify_client_state *state, const work_verify_asked *event,
                                   const work_control_check *record) {
    uint16_t slot = verify_client_slot_free(state);
    verify_client_item *item;
    if (slot >= VERIFY_CLIENT_QUEUE) return;
    item = &state->items[slot];
    memset(item, 0, sizeof *item);
    memcpy(item->frame_hash, event->frame_hash, WORK_HASH_BYTES);
    item->run_id = event->run_id;
    item->step_index = event->step_index;
    item->question_code = event->question_code;
    item->question_kind = event->question_code == WORK_QID_READBACK_OUTCOME ? WORK_QKIND_READBACK : WORK_QKIND_STEP;
    item->field_code = WORK_FIELD_NONE;
    if (record != NULL && record->label_len <= WORK_CONTROL_LABEL_BYTES) {
        item->label_len = record->label_len;
        memcpy(item->label, record->label, WORK_CONTROL_LABEL_BYTES);
    }
    item->wait_fresh = 1u;
    item->used = 1u;
}

void verify_client_state_on_verify_asked(verify_client_state *state, const ev_head *head,
                                         const work_verify_asked *event) {
    verify_client_local_target target;
    (void)head;
    if (state == NULL || event == NULL || !verify_client_asked_fields_ok(event)) return;
    if (verify_client_control_record(state, event) != NULL) {
        if (state->pending.active == 0u) verify_client_control_fold_ask(state, event);
        return;
    }
    if (verify_client_local_path(state, event, &target)) {
        if (state->pending.active == 0u) verify_client_local_fold_ask(state, event, &target);
        return;
    }
    if (state->codec == NULL || !verify_client_asked_ok(event)) return;
    verify_client_item_from_asked(state, event, NULL);
}

void verify_client_state_on_preview_asked(verify_client_state *state, const ev_head *head,
                                          const work_preview_asked *event) {
    uint16_t slot;
    verify_client_item *item;
    (void)head;
    if (state->codec == NULL || !verify_client_preview_ok(event)) return;
    slot = verify_client_slot_free(state);
    if (slot >= VERIFY_CLIENT_QUEUE) return;
    item = &state->items[slot];
    memset(item, 0, sizeof *item);
    memcpy(item->frame_hash, event->frame_hash, WORK_HASH_BYTES);
    memcpy(item->field_hash, event->field_hash, WORK_HASH_BYTES);
    item->run_id = event->run_id;
    item->step_index = event->step_index;
    item->question_code = event->question_code;
    item->question_kind = WORK_QKIND_PREVIEW;
    item->field_code = event->field_code;
    item->wait_fresh = 1u;
    item->used = 1u;
}

void verify_client_state_on_timeout_set(verify_client_state *state, const ev_head *head,
                                        const work_verify_timeout_set *event) {
    (void)head;
    if (event->timeout_ticks < VERIFY_CLIENT_TIMEOUT_MIN || event->timeout_ticks > VERIFY_CLIENT_TIMEOUT_MAX) return;
    state->timeout_ticks = event->timeout_ticks;
    state->timeout_set = 1u;
}

void verify_client_state_on_clock_tick(verify_client_state *state, const ev_head *head, const clock_tick *event) {
    uint32_t limit = verify_client_timeout_limit(state);
    (void)head;
    for (uint16_t index = 0u; index < VERIFY_CLIENT_QUEUE; index++) {
        verify_client_item_tick(&state->items[index], limit, event);
    }
    for (uint16_t index = 0u; index < VERIFY_CLIENT_QUEUE; index++) {
        verify_client_item *item = &state->items[index];
        if (item->used != 0u && item->call == 0u && item->expired != 0u) memset(item, 0, sizeof *item);
    }
    verify_client_landmark_clock_tick(state, event);
}

void verify_client_state_on_want(verify_client_state *state, const ev_head *head, const outcall_want *event) {
    verify_client_arg arg;
    uint16_t slot;
    (void)head;
    if (event->service != VERIFY_CLIENT_SERVICE || event->operation != VERIFY_CLIENT_OPERATION) return;
    memcpy(&arg, event->arg, sizeof arg);
    if (!verify_client_reserved_zero(arg.reserved, sizeof arg.reserved)) return;
    slot = verify_client_slot_unassigned(state);
    if (slot >= VERIFY_CLIENT_QUEUE) return;
    state->items[slot].call = event->call;
    state->items[slot].frame_bytes = arg.frame_bytes;
    state->items[slot].field_bytes = arg.field_bytes;
    state->next_call = event->call == UINT32_MAX ? 1u : event->call + 1u;
}

void verify_client_state_on_go(verify_client_state *state, const ev_head *head, const outcall_go *event) {
    uint16_t slot;
    if (event->service != VERIFY_CLIENT_SERVICE || event->operation != VERIFY_CLIENT_OPERATION) return;
    slot = verify_client_slot_call(state, event->call);
    if (slot >= VERIFY_CLIENT_QUEUE) return;
    if (state->items[slot].go_seq != 0u) return;
    state->items[slot].go_seq = head->seq;
}

void verify_client_state_on_answered(verify_client_state *state, const ev_head *head,
                                     const outcall_answered_blobs *event) {
    uint16_t slot;
    (void)head;
    slot = verify_client_slot_go(state, event->go_seq);
    if (slot >= VERIFY_CLIENT_QUEUE) return;
    state->items[slot].answered = 1u;
}

void verify_client_state_on_done(verify_client_state *state, const ev_head *head, const outcall_done *event) {
    uint16_t slot;
    (void)head;
    if (event->service != VERIFY_CLIENT_SERVICE) return;
    slot = verify_client_slot_call(state, event->call);
    if (slot >= VERIFY_CLIENT_QUEUE) return;
    memset(&state->items[slot], 0, sizeof state->items[slot]);
}

void verify_client_state_on_started(verify_client_state *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(state->items, 0, sizeof state->items);
    memset(&state->pending, 0, sizeof state->pending);
    state->next_call = 0u;
    verify_client_landmark_request_clear(state);
}
