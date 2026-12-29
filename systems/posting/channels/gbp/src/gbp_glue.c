#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_glue.h"

static void gbp_thunk_outcall_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event; memcpy(&event, payload, sizeof event);
    gbp_on_outcall_go(view, head, &event, out);
}

static void gbp_thunk_outcall_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    outcall_answered event; memcpy(&event, payload, sizeof event);
    gbp_on_outcall_answered(view, head, &event, out);
}

static void gbp_calls_thunk_outcall_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event; memcpy(&event, payload, sizeof event);
    gbp_calls_on_outcall_go(state, head, &event);
}

static void gbp_calls_thunk_outcall_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event; memcpy(&event, payload, sizeof event);
    gbp_calls_on_outcall_result(state, head, &event);
}

static void gbp_calls_thunk_outcall_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event; memcpy(&event, payload, sizeof event);
    gbp_calls_on_outcall_done(state, head, &event);
}

static void gbp_calls_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event; memcpy(&event, payload, sizeof event);
    gbp_calls_on_rt_started(state, head, &event);
}

static const ev_emit gbp_outcall_go_emits[] = {
    {.kind = CHANNELS_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit gbp_outcall_answered_emits[] = {
    {.kind = CHANNELS_REFUSAL_TEXT, .most = 1, .entry = &channels_refusal_text_entry},
    {.kind = CHANNELS_ADDRESS, .most = 1, .entry = &channels_address_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_handler gbp_handlers[] = {
    {.kind = CHANNELS_OUTCALL_GO,
     .least = sizeof(outcall_go),
     .entry = &outcall_go_entry,
     .handle = gbp_thunk_outcall_go,
     .emits = gbp_outcall_go_emits,
     .emit_count = 2},
    {.kind = CHANNELS_OUTCALL_ANSWERED,
     .least = sizeof(outcall_answered),
     .entry = &outcall_answered_entry,
     .handle = gbp_thunk_outcall_answered,
     .emits = gbp_outcall_answered_emits,
     .emit_count = 3},
};

static const ev_fold gbp_calls_folds[] = {
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = gbp_calls_thunk_outcall_go},
    {.kind = CHANNELS_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = gbp_calls_thunk_outcall_result},
    {.kind = CHANNELS_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = gbp_calls_thunk_outcall_done},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = gbp_calls_thunk_rt_started},
};

static const ev_selector gbp_selectors[] = {
    {.name = "channels.gbp_calls",
     .offset = 0,
     .bytes = sizeof(gbp_parse_state),
     .folds = gbp_calls_folds,
     .fold_count = 4},
};

enum { GBP_READ_CONTENT, GBP_READ_CALLS, GBP_READ_SENDS };

static const ev_read gbp_reads[] = {
    [GBP_READ_CONTENT] = {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    [GBP_READ_CALLS] = {.selector = "channels.gbp_calls", .bytes = sizeof(gbp_parse_state)},
    [GBP_READ_SENDS] = {.selector = "channels.sends", .bytes = sizeof(chan_sends_state)},
};

const ev_module gbp_module = {
    .name = "channels.gbp",
    .handlers = gbp_handlers,
    .handler_count = 2,
    .reads = gbp_reads,
    .read_count = 3,
    .selectors = gbp_selectors,
    .selector_count = 1,
    .state_bytes = sizeof(gbp_state),
    .scratch_bytes = GBP_REQUEST_SCRATCH_BYTES,
};

const posting_content_state *gbp_read_content(const ev_view *view) {
    return ev_view_state(view, GBP_READ_CONTENT, sizeof(posting_content_state));
}

const gbp_parse_state *gbp_read_calls(const ev_view *view) {
    return ev_view_state(view, GBP_READ_CALLS, sizeof(gbp_parse_state));
}

const chan_sends_state *gbp_read_sends(const ev_view *view) {
    return ev_view_state(view, GBP_READ_SENDS, sizeof(chan_sends_state));
}

unsigned char *gbp_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes); if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}

void gbp_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_RESULT, sizeof *event); if (payload == NULL) return;
    memcpy(payload, event, sizeof *event); ev_commit(out);
}

unsigned char *gbp_emit_refusal(ev_out *out, const channels_refusal_text *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_REFUSAL_TEXT, CHANNELS_REFUSAL_TEXT_BYTES + tail_bytes); if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}

unsigned char *gbp_emit_address(ev_out *out, const channels_address *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_ADDRESS, CHANNELS_ADDRESS_BYTES + tail_bytes); if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
