#include <string.h>

#include "systems/posting/channels/chan_picture/src/chan_picture_internal.h"

static void chan_picture_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    channels_picture_wanted event;
    memcpy(&event, payload, sizeof event);
    chan_picture_on_wanted(view, head, &event, out);
}

static void chan_picture_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    chan_picture_on_tick(view, head, &event, out);
}

static void chan_picture_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    chan_picture_on_go(view, head, &event, out);
}

static void chan_picture_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    chan_picture_on_answered(view, head, &event, out);
}

static void chan_picture_thunk_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    chan_picture_on_done(view, head, &event, out);
}

static void chan_picture_state_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    channels_picture_wanted event;
    memcpy(&event, payload, sizeof event);
    chan_picture_state_on_wanted(state, head, &event);
}

static void chan_picture_state_thunk_said(void *state, const ev_head *head, const unsigned char *payload) {
    channels_picture_said event;
    memcpy(&event, payload, sizeof event);
    chan_picture_state_on_said(state, head, &event);
}

static void chan_picture_state_thunk_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event;
    memcpy(&event, payload, sizeof event);
    chan_picture_state_on_want(state, head, &event);
}

static void chan_picture_state_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    chan_picture_state_on_go(state, head, &event);
}

static void chan_picture_state_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    chan_picture_state_on_done(state, head, &event);
}

static void chan_picture_state_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    chan_picture_state_on_tick(state, head, &event);
}

static void chan_picture_state_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    chan_picture_state_on_wake(state, head, &event);
}

static const ev_emit chan_picture_wanted_emits[] = {
    {.kind = CHANNELS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit chan_picture_tick_emits[] = {
    {.kind = CHANNELS_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = CHANNELS_PICTURE_SAID, .most = 1, .entry = &channels_picture_said_entry},
    {.kind = CHANNELS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit chan_picture_go_emits[] = {
    {.kind = CHANNELS_OUTCALL_REQUEST_HEADERS, .most = 1, .entry = &outcall_request_headers_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit chan_picture_answered_emits[] = {
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit chan_picture_done_emits[] = {
    {.kind = CHANNELS_PICTURE_SAID, .most = 1, .entry = &channels_picture_said_entry},
    {.kind = CHANNELS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler chan_picture_handlers[] = {
    {.kind = CHANNELS_PICTURE_WANTED, .least = sizeof(channels_picture_wanted), .entry = &channels_picture_wanted_entry,
     .handle = chan_picture_thunk_wanted, .emits = chan_picture_wanted_emits,
     .emit_count = sizeof chan_picture_wanted_emits / sizeof chan_picture_wanted_emits[0]},
    {.kind = CHANNELS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = chan_picture_thunk_tick,
     .emits = chan_picture_tick_emits,
     .emit_count = sizeof chan_picture_tick_emits / sizeof chan_picture_tick_emits[0]},
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .handle = chan_picture_thunk_go,
     .emits = chan_picture_go_emits,
     .emit_count = sizeof chan_picture_go_emits / sizeof chan_picture_go_emits[0]},
    {.kind = CHANNELS_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = chan_picture_thunk_answered, .emits = chan_picture_answered_emits,
     .emit_count = sizeof chan_picture_answered_emits / sizeof chan_picture_answered_emits[0]},
    {.kind = CHANNELS_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry, .handle = chan_picture_thunk_done,
     .emits = chan_picture_done_emits,
     .emit_count = sizeof chan_picture_done_emits / sizeof chan_picture_done_emits[0]},
};

static const ev_fold chan_picture_state_folds[] = {
    {.kind = CHANNELS_PICTURE_WANTED, .least = sizeof(channels_picture_wanted), .entry = &channels_picture_wanted_entry,
     .fold = chan_picture_state_thunk_wanted},
    {.kind = CHANNELS_PICTURE_SAID, .least = sizeof(channels_picture_said), .entry = &channels_picture_said_entry,
     .fold = chan_picture_state_thunk_said},
    {.kind = CHANNELS_OUTCALL_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry, .fold = chan_picture_state_thunk_want},
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .fold = chan_picture_state_thunk_go},
    {.kind = CHANNELS_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry, .fold = chan_picture_state_thunk_done},
    {.kind = CHANNELS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = chan_picture_state_thunk_tick},
    {.kind = CHANNELS_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = chan_picture_state_thunk_wake},
};

static const ev_selector chan_picture_selectors[] = {
    {.name = "channels.picture", .offset = 0, .bytes = sizeof(chan_picture_state), .folds = chan_picture_state_folds,
     .fold_count = sizeof chan_picture_state_folds / sizeof chan_picture_state_folds[0]},
};

static const ev_read chan_picture_reads[] = {
    {.selector = "channels.picture", .bytes = sizeof(chan_picture_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
};

const ev_module chan_picture_module = {
    .name = "channels.picture",
    .handlers = chan_picture_handlers,
    .handler_count = sizeof chan_picture_handlers / sizeof chan_picture_handlers[0],
    .reads = chan_picture_reads,
    .read_count = sizeof chan_picture_reads / sizeof chan_picture_reads[0],
    .selectors = chan_picture_selectors,
    .selector_count = sizeof chan_picture_selectors / sizeof chan_picture_selectors[0],
    .state_bytes = sizeof(chan_picture_state),
    .scratch_bytes = sizeof(chan_picture_scratch),
};

const chan_picture_state *chan_picture_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(chan_picture_state));
}

const posting_content_state *chan_picture_read_content(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(posting_content_state));
}

bool chan_picture_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool chan_picture_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool chan_picture_emit_said(ev_out *out, const channels_picture_said *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_PICTURE_SAID, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *chan_picture_emit_request(ev_out *out, const outcall_request_headers *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_REQUEST_HEADERS, OUTCALL_REQUEST_HEADERS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
