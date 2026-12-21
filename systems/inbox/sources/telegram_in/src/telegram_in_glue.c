#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/sources/telegram_in/src/telegram_in_internal.h"

static void telegram_in_thunk_clock_tick(const ev_view *view, const ev_head *head,
                                         const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    telegram_in_on_clock_tick(view, head, &event, out);
}

static void telegram_in_thunk_outcall_go(const ev_view *view, const ev_head *head,
                                         const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    telegram_in_on_outcall_go(view, head, &event, out);
}

static void telegram_in_thunk_outcall_answered(const ev_view *view, const ev_head *head,
                                               const unsigned char *payload, ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    telegram_in_on_outcall_answered(view, head, &event, out);
}

static void telegram_in_thunk_outcall_done(const ev_view *view, const ev_head *head,
                                           const unsigned char *payload, ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    telegram_in_on_outcall_done(view, head, &event, out);
}

static void telegram_in_poll_thunk_outcall_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_outcall_want(state, head, &event);
}

static void telegram_in_poll_thunk_outcall_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_outcall_go(state, head, &event);
}

static void telegram_in_poll_thunk_outcall_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_outcall_result(state, head, &event);
}

static void telegram_in_poll_thunk_offset_advanced(void *state, const ev_head *head, const unsigned char *payload) {
    sources_offset_advanced event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_offset_advanced(state, head, &event);
}

static void telegram_in_poll_thunk_chat_added(void *state, const ev_head *head, const unsigned char *payload) {
    sources_chat_change event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_chat_added(state, head, &event);
}

static void telegram_in_poll_thunk_chat_removed(void *state, const ev_head *head, const unsigned char *payload) {
    sources_chat_change event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_chat_removed(state, head, &event);
}

static void telegram_in_poll_thunk_settings_set(void *state, const ev_head *head, const unsigned char *payload) {
    sources_settings_set event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_settings_set(state, head, &event);
}

static void telegram_in_poll_thunk_enabled_set(void *state, const ev_head *head, const unsigned char *payload) {
    sources_source_enabled_set event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_enabled_set(state, head, &event);
}

static void telegram_in_poll_thunk_stopped(void *state, const ev_head *head, const unsigned char *payload) {
    sources_stopped event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_stopped(state, head, &event);
}

static void telegram_in_poll_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_clock_tick(state, head, &event);
}

static void telegram_in_poll_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_clock_wake(state, head, &event);
}

static void telegram_in_poll_thunk_outcall_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    telegram_in_poll_on_outcall_done(state, head, &event);
}

static const ev_emit telegram_in_tick_emits[] = {
    {.kind = SOURCES_POLL_STARTED, .most = 1, .entry = &sources_poll_started_entry},
    {.kind = SOURCES_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = SOURCES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit telegram_in_go_emits[] = {
    {.kind = SOURCES_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
};

static const ev_emit telegram_in_answered_emits[] = {
    {.kind = SOURCES_MESSAGE_READY, .most = SOURCES_LIMIT_MAX, .entry = &sources_message_ready_entry},
    {.kind = SOURCES_TEXT_SPAN, .most = SOURCES_LIMIT_MAX, .entry = &sources_text_span_entry},
    {.kind = SOURCES_RECIPIENT_BLOB, .most = SOURCES_LIMIT_MAX, .entry = &sources_recipient_blob_entry},
    {.kind = SOURCES_OFFSET_ADVANCED, .most = 1, .entry = &sources_offset_advanced_entry},
    {.kind = SOURCES_STOPPED, .most = 1, .entry = &sources_stopped_entry},
    {.kind = SOURCES_POLL_ENDED, .most = 1, .entry = &sources_poll_ended_entry},
    {.kind = SOURCES_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit telegram_in_done_emits[] = {
    {.kind = SOURCES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler telegram_in_handlers[] = {
    {.kind = SOURCES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = telegram_in_thunk_clock_tick, .emits = telegram_in_tick_emits, .emit_count = 3},
    {.kind = SOURCES_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = telegram_in_thunk_outcall_go, .emits = telegram_in_go_emits, .emit_count = 1},
    {.kind = SOURCES_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = telegram_in_thunk_outcall_answered, .emits = telegram_in_answered_emits, .emit_count = 7},
    {.kind = SOURCES_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = telegram_in_thunk_outcall_done, .emits = telegram_in_done_emits, .emit_count = 1},
};

static const ev_fold telegram_in_poll_folds[] = {
    {.kind = SOURCES_OUTCALL_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry,
     .fold = telegram_in_poll_thunk_outcall_want},
    {.kind = SOURCES_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = telegram_in_poll_thunk_outcall_go},
    {.kind = SOURCES_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = telegram_in_poll_thunk_outcall_result},
    {.kind = SOURCES_OFFSET_ADVANCED, .least = sizeof(sources_offset_advanced), .entry = &sources_offset_advanced_entry,
     .fold = telegram_in_poll_thunk_offset_advanced},
    {.kind = SOURCES_CHAT_ADDED, .least = sizeof(sources_chat_change), .entry = &sources_chat_added_entry,
     .fold = telegram_in_poll_thunk_chat_added},
    {.kind = SOURCES_CHAT_REMOVED, .least = sizeof(sources_chat_change), .entry = &sources_chat_removed_entry,
     .fold = telegram_in_poll_thunk_chat_removed},
    {.kind = SOURCES_SETTINGS_SET, .least = sizeof(sources_settings_set), .entry = &sources_settings_set_entry,
     .fold = telegram_in_poll_thunk_settings_set},
    {.kind = SOURCES_SOURCE_ENABLED_SET, .least = sizeof(sources_source_enabled_set),
     .entry = &sources_source_enabled_set_entry, .fold = telegram_in_poll_thunk_enabled_set},
    {.kind = SOURCES_STOPPED, .least = sizeof(sources_stopped), .entry = &sources_stopped_entry,
     .fold = telegram_in_poll_thunk_stopped},
    {.kind = SOURCES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = telegram_in_poll_thunk_clock_tick},
    {.kind = SOURCES_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = telegram_in_poll_thunk_clock_wake},
    {.kind = SOURCES_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = telegram_in_poll_thunk_outcall_done},
};

static const ev_selector telegram_in_selectors[] = {
    {.name = "sources.telegram_in", .offset = offsetof(telegram_in_state, poll), .bytes = sizeof(telegram_in_poll),
     .folds = telegram_in_poll_folds, .fold_count = sizeof telegram_in_poll_folds / sizeof telegram_in_poll_folds[0]},
};

static const ev_read telegram_in_reads[] = {
    {.selector = "sources.telegram_in", .bytes = sizeof(telegram_in_poll)},
};

const ev_module telegram_in_module = {
    .name = "sources.telegram_in",
    .handlers = telegram_in_handlers,
    .handler_count = sizeof telegram_in_handlers / sizeof telegram_in_handlers[0],
    .reads = telegram_in_reads,
    .read_count = sizeof telegram_in_reads / sizeof telegram_in_reads[0],
    .selectors = telegram_in_selectors,
    .selector_count = sizeof telegram_in_selectors / sizeof telegram_in_selectors[0],
    .state_bytes = sizeof(telegram_in_state),
    .scratch_bytes = TELEGRAM_IN_SCRATCH_BYTES,
};

const telegram_in_poll *telegram_in_read_poll(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(telegram_in_poll));
}

bool telegram_in_emit_poll_started(ev_out *out, const sources_poll_started *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_POLL_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool telegram_in_emit_poll_ended(ev_out *out, const sources_poll_ended *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_POLL_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool telegram_in_emit_offset_advanced(ev_out *out, const sources_offset_advanced *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_OFFSET_ADVANCED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool telegram_in_emit_stopped(ev_out *out, const sources_stopped *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_STOPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool telegram_in_emit_text_span(ev_out *out, const sources_text_span *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_TEXT_SPAN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool telegram_in_emit_recipient_blob(ev_out *out, const sources_recipient_blob *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_RECIPIENT_BLOB, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool telegram_in_emit_message_ready(ev_out *out, const sources_message_ready *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_MESSAGE_READY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool telegram_in_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool telegram_in_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *telegram_in_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SOURCES_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool telegram_in_emit_wake(ev_out *out, const clock_wake *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_CLOCK_WAKE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
