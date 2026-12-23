#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/instagram/src/instagram_glue.h"

static void instagram_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    instagram_on_answered(view, head, &event, out);
}

static void instagram_calls_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    instagram_calls_on_go(state, head, &event);
}

static void instagram_calls_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    instagram_calls_on_result(state, head, &event);
}

static void instagram_calls_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    instagram_calls_on_started(state, head, &event);
}

static void instagram_calls_thunk_carousel_item_ready(void *state, const ev_head *head,
                                                      const unsigned char *payload) {
    channels_carousel_item_ready event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    instagram_calls_on_carousel_item_ready(state, head, &event, tail);
}

static const ev_emit instagram_answered_emits[] = {
    {.kind = CHANNELS_REFUSAL_TEXT, .most = 1, .entry = &channels_refusal_text_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = CHANNELS_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = CHANNELS_ADDRESS, .most = 1, .entry = &channels_address_entry},
};

static const ev_handler instagram_handlers[] = {
    {.kind = CHANNELS_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = instagram_thunk_answered, .emits = instagram_answered_emits,
     .emit_count = sizeof instagram_answered_emits / sizeof instagram_answered_emits[0]},
};

static const ev_fold instagram_calls_folds[] = {
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = instagram_calls_thunk_go},
    {.kind = CHANNELS_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = instagram_calls_thunk_result},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = instagram_calls_thunk_started},
    {.kind = CHANNELS_CAROUSEL_ITEM_READY, .least = sizeof(channels_carousel_item_ready),
     .entry = &channels_carousel_item_ready_entry, .fold = instagram_calls_thunk_carousel_item_ready},
};

static const ev_selector instagram_selectors[] = {
    {.name = "channels.instagram_calls", .offset = offsetof(instagram_state, calls), .bytes = sizeof(instagram_calls),
     .folds = instagram_calls_folds, .fold_count = sizeof instagram_calls_folds / sizeof instagram_calls_folds[0]},
};

static const ev_read instagram_reads[] = {
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "channels.instagram_calls", .bytes = sizeof(instagram_calls)},
    {.selector = "channels.sends", .bytes = sizeof(chan_sends_state)},
};

const ev_module instagram_2_module = {
    .name = "channels.instagram_parse",
    .handlers = instagram_handlers,
    .handler_count = sizeof instagram_handlers / sizeof instagram_handlers[0],
    .reads = instagram_reads,
    .read_count = sizeof instagram_reads / sizeof instagram_reads[0],
    .selectors = instagram_selectors,
    .selector_count = sizeof instagram_selectors / sizeof instagram_selectors[0],
    .state_bytes = sizeof(instagram_state),
    .scratch_bytes = sizeof(instagram_parse_work),
};
