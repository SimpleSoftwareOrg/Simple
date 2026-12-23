#include <string.h>

#include "systems/posting/channels/notice_send/src/notice_send_internal.h"

static void notice_send_thunk_notice_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_notice_wanted event;
    memcpy(&event, payload, sizeof event);
    notice_send_on_notice_wanted(view, head, &event, out);
}

static void notice_send_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    notice_send_on_clock_tick(view, head, &event, out);
}

static void notice_send_thunk_outcall_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    notice_send_on_outcall_go(view, head, &event, out);
}

static void notice_send_thunk_outcall_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    notice_send_on_outcall_answered(view, head, &event, out);
}

static void notice_send_thunk_outcall_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    notice_send_on_outcall_done(view, head, &event, out);
}

static void notice_send_state_thunk_notices_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_notices_set event;
    memcpy(&event, payload, sizeof event);
    notice_send_state_on_notices_set(state, head, &event);
}

static void notice_send_state_thunk_notice_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_notice_wanted event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    notice_send_state_on_notice_wanted(state, head, &event, tail);
}

static void notice_send_state_thunk_outcall_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    notice_send_state_on_outcall_go(state, head, &event);
}

static void notice_send_state_thunk_outcall_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event;
    memcpy(&event, payload, sizeof event);
    notice_send_state_on_outcall_want(state, head, &event);
}

static void notice_send_state_thunk_notice_ended(void *state, const ev_head *head, const unsigned char *payload) {
    channels_notice_ended event;
    memcpy(&event, payload, sizeof event);
    notice_send_state_on_notice_ended(state, head, &event);
}

static void notice_send_state_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    notice_send_state_on_clock_tick(state, head, &event);
}

static void notice_send_state_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    notice_send_state_on_clock_wake(state, head, &event);
}

static const ev_emit notice_send_notice_wanted_emits[] = {
    {.kind = CHANNELS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit notice_send_clock_tick_emits[] = {
    {.kind = CHANNELS_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = CHANNELS_NOTICE_ENDED, .most = 1, .entry = &channels_notice_ended_entry},
};

static const ev_emit notice_send_outcall_go_emits[] = {
    {.kind = CHANNELS_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit notice_send_outcall_answered_emits[] = {
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit notice_send_outcall_done_emits[] = {
    {.kind = CHANNELS_NOTICE_ENDED, .most = 1, .entry = &channels_notice_ended_entry},
};

static const ev_handler notice_send_handlers[] = {
    {.kind = NOTICE_SEND_SLOT_WANTED, .least = sizeof(editorial_notice_wanted), .entry = &editorial_notice_wanted_entry,
     .handle = notice_send_thunk_notice_wanted, .emits = notice_send_notice_wanted_emits,
     .emit_count = sizeof notice_send_notice_wanted_emits / sizeof notice_send_notice_wanted_emits[0]},
    {.kind = CHANNELS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = notice_send_thunk_clock_tick, .emits = notice_send_clock_tick_emits,
     .emit_count = sizeof notice_send_clock_tick_emits / sizeof notice_send_clock_tick_emits[0]},
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = notice_send_thunk_outcall_go, .emits = notice_send_outcall_go_emits,
     .emit_count = sizeof notice_send_outcall_go_emits / sizeof notice_send_outcall_go_emits[0]},
    {.kind = CHANNELS_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = notice_send_thunk_outcall_answered, .emits = notice_send_outcall_answered_emits,
     .emit_count = sizeof notice_send_outcall_answered_emits / sizeof notice_send_outcall_answered_emits[0]},
    {.kind = CHANNELS_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = notice_send_thunk_outcall_done, .emits = notice_send_outcall_done_emits,
     .emit_count = sizeof notice_send_outcall_done_emits / sizeof notice_send_outcall_done_emits[0]},
};

static const ev_read notice_send_reads[] = {
    {.selector = "channels.notice_send", .bytes = sizeof(notice_send_state)},
};

static const ev_fold notice_send_state_folds[] = {
    {.kind = NOTICE_SEND_SLOT_SET, .least = sizeof(editorial_notices_set), .entry = &editorial_notices_set_entry,
     .fold = notice_send_state_thunk_notices_set},
    {.kind = NOTICE_SEND_SLOT_WANTED, .least = sizeof(editorial_notice_wanted), .entry = &editorial_notice_wanted_entry,
     .fold = notice_send_state_thunk_notice_wanted},
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = notice_send_state_thunk_outcall_go},
    {.kind = CHANNELS_OUTCALL_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry,
     .fold = notice_send_state_thunk_outcall_want},
    {.kind = CHANNELS_NOTICE_ENDED, .least = sizeof(channels_notice_ended), .entry = &channels_notice_ended_entry,
     .fold = notice_send_state_thunk_notice_ended},
    {.kind = CHANNELS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = notice_send_state_thunk_clock_tick},
    {.kind = CHANNELS_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = notice_send_state_thunk_clock_wake},
};

static const ev_selector notice_send_selectors[] = {
    {.name = "channels.notice_send", .offset = 0, .bytes = sizeof(notice_send_state),
     .folds = notice_send_state_folds, .fold_count = sizeof notice_send_state_folds / sizeof notice_send_state_folds[0]},
};

static const ev_entry *const notice_send_slots[] = {&editorial_notices_set_entry, &editorial_notice_wanted_entry};

const ev_module notice_send_module = {
    .name = "channels.notice_send",
    .handlers = notice_send_handlers,
    .handler_count = sizeof notice_send_handlers / sizeof notice_send_handlers[0],
    .reads = notice_send_reads,
    .read_count = sizeof notice_send_reads / sizeof notice_send_reads[0],
    .selectors = notice_send_selectors,
    .selector_count = sizeof notice_send_selectors / sizeof notice_send_selectors[0],
    .slots = notice_send_slots,
    .slot_count = sizeof notice_send_slots / sizeof notice_send_slots[0],
    .state_bytes = sizeof(notice_send_state),
    .scratch_bytes = sizeof(notice_send_scratch),
};

const notice_send_state *notice_send_read_notice_send(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(notice_send_state));
}

bool notice_send_emit_outcall_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool notice_send_emit_outcall_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool notice_send_emit_notice_ended(ev_out *out, const channels_notice_ended *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_NOTICE_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *notice_send_emit_outcall_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
