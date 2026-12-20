#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/telegram/src/telegram_glue.h"

static void telegram_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    telegram_on_go(view, head, &event, out);
}

static void telegram_thunk_answered(const ev_view *view, const ev_head *head,
                                    const unsigned char *payload, ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    telegram_on_answered(view, head, &event, out);
}

static void telegram_gos_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    telegram_gos_on_go(state, head, &event);
}

static void telegram_gos_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    telegram_gos_on_answered(state, head, &event);
}

static void telegram_gos_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    telegram_gos_on_result(state, head, &event);
}

static void telegram_gos_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    telegram_gos_on_done(state, head, &event);
}

static void telegram_gos_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    telegram_gos_on_started(state, head, &event);
}

static const ev_emit telegram_go_emits[] = {
    {.kind = CHANNELS_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit telegram_answered_emits[] = {
    {.kind = CHANNELS_REFUSAL_TEXT, .most = 1, .entry = &channels_refusal_text_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_handler telegram_handlers[] = {
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = telegram_thunk_go, .emits = telegram_go_emits, .emit_count = 2},
    {.kind = CHANNELS_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = telegram_thunk_answered, .emits = telegram_answered_emits, .emit_count = 2},
};

static const ev_fold telegram_gos_folds[] = {
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = telegram_gos_thunk_go},
    {.kind = CHANNELS_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .fold = telegram_gos_thunk_answered},
    {.kind = CHANNELS_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = telegram_gos_thunk_result},
    {.kind = CHANNELS_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = telegram_gos_thunk_done},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = telegram_gos_thunk_started},
};

static const ev_selector telegram_selectors[] = {
    {.name = "channels.telegram_parse", .offset = offsetof(telegram_state, gos), .bytes = sizeof(telegram_go_table),
     .folds = telegram_gos_folds, .fold_count = 5},
};

static const ev_read telegram_reads[] = {
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "channels.telegram_parse", .bytes = sizeof(telegram_go_table)},
};

const ev_module telegram_module = {
    .name = "channels.telegram",
    .handlers = telegram_handlers,
    .handler_count = 2,
    .reads = telegram_reads,
    .read_count = 2,
    .selectors = telegram_selectors,
    .selector_count = 1,
    .state_bytes = sizeof(telegram_state),
    .scratch_bytes = sizeof(telegram_scratch),
};

const posting_content_state *telegram_read_content(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posting_content_state));
}

const telegram_go_table *telegram_read_gos(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(telegram_go_table));
}

unsigned char *telegram_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool telegram_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *telegram_emit_refusal(ev_out *out, const channels_refusal_text *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_REFUSAL_TEXT, CHANNELS_REFUSAL_TEXT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
