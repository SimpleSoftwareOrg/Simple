#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/viber/src/viber_glue.h"
#include "systems/posting/channels/viber/src/viber_parse_part.h"

static void viber_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_answered_headers event;
    memcpy(&event, payload, sizeof event);
    viber_on_answered(view, head, &event, out);
}

static void viber_gos_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    viber_gos_on_go(state, head, &event);
}

static void viber_gos_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_answered_headers event;
    memcpy(&event, payload, sizeof event);
    viber_gos_on_answered(state, head, &event);
}

static void viber_gos_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    viber_gos_on_result(state, head, &event);
}

static void viber_gos_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    viber_gos_on_done(state, head, &event);
}

static void viber_gos_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    viber_gos_on_started(state, head, &event);
}

static const ev_emit viber_answered_emits[] = {
    {.kind = CHANNELS_REFUSAL_TEXT, .most = 1, .entry = &channels_refusal_text_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = CHANNELS_OUTCALL_REQUEST_HEADERS, .most = 1, .entry = &outcall_request_headers_entry},
};

static const ev_handler viber_handlers[] = {
    {.kind = CHANNELS_OUTCALL_ANSWERED_HEADERS, .least = sizeof(outcall_answered_headers),
     .entry = &outcall_answered_headers_entry, .handle = viber_thunk_answered,
     .emits = viber_answered_emits, .emit_count = sizeof viber_answered_emits / sizeof viber_answered_emits[0]},
};

static const ev_fold viber_gos_folds[] = {
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = viber_gos_thunk_go},
    {.kind = CHANNELS_OUTCALL_ANSWERED_HEADERS, .least = sizeof(outcall_answered_headers),
     .entry = &outcall_answered_headers_entry, .fold = viber_gos_thunk_answered},
    {.kind = CHANNELS_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = viber_gos_thunk_result},
    {.kind = CHANNELS_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = viber_gos_thunk_done},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = viber_gos_thunk_started},
};

static const ev_selector viber_selectors[] = {
    {.name = "channels.viber_parse", .offset = offsetof(viber_state, gos), .bytes = sizeof(viber_go_table),
     .folds = viber_gos_folds, .fold_count = sizeof viber_gos_folds / sizeof viber_gos_folds[0]},
};

static const ev_read viber_reads[] = {
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "channels.viber_parse", .bytes = sizeof(viber_go_table)},
};

const ev_module viber_2_module = {
    .name = "channels.viber_parse",
    .handlers = viber_handlers,
    .handler_count = sizeof viber_handlers / sizeof viber_handlers[0],
    .reads = viber_reads,
    .read_count = sizeof viber_reads / sizeof viber_reads[0],
    .selectors = viber_selectors,
    .selector_count = sizeof viber_selectors / sizeof viber_selectors[0],
    .state_bytes = sizeof(viber_state),
    .scratch_bytes = sizeof(viber_parse_work),
};
