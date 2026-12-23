#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/facebook/src/facebook_glue.h"

static void facebook_thunk_outcall_go(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    facebook_on_outcall_go(view, head, &event, out);
}

static void facebook_thunk_outcall_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    facebook_on_outcall_answered(view, head, &event, out);
}

static void facebook_book_thunk_outcall_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    facebook_book_on_outcall_go(state, head, &event);
}

static void facebook_book_thunk_outcall_answered(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    facebook_book_on_outcall_answered(state, head, &event);
}

static void facebook_book_thunk_outcall_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    facebook_book_on_outcall_done(state, head, &event);
}

static void facebook_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    facebook_book_on_started(state, head, &event);
}

static const ev_emit facebook_outcall_go_emits[] = {
    {.kind = CHANNELS_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit facebook_outcall_answered_emits[] = {
    {.kind = CHANNELS_REFUSAL_TEXT, .most = 1, .entry = &channels_refusal_text_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_handler facebook_handlers[] = {
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = facebook_thunk_outcall_go, .emits = facebook_outcall_go_emits,
     .emit_count = sizeof facebook_outcall_go_emits / sizeof facebook_outcall_go_emits[0]},
    {.kind = CHANNELS_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = facebook_thunk_outcall_answered, .emits = facebook_outcall_answered_emits,
     .emit_count = sizeof facebook_outcall_answered_emits / sizeof facebook_outcall_answered_emits[0]},
};

static const ev_fold facebook_book_folds[] = {
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = facebook_book_thunk_outcall_go},
    {.kind = CHANNELS_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .fold = facebook_book_thunk_outcall_answered},
    {.kind = CHANNELS_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = facebook_book_thunk_outcall_done},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = facebook_book_thunk_started},
};

static const ev_selector facebook_selectors[] = {
    {.name = "channels.facebook_book", .offset = offsetof(facebook_state, book), .bytes = sizeof(facebook_book),
     .folds = facebook_book_folds, .fold_count = sizeof facebook_book_folds / sizeof facebook_book_folds[0]},
};

static const ev_read facebook_reads[] = {
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "channels.facebook_book", .bytes = sizeof(facebook_book)},
    {.selector = "channels.sends", .bytes = sizeof(chan_sends_state)},
};

const ev_module facebook_module = {
    .name = "channels.facebook",
    .handlers = facebook_handlers,
    .handler_count = sizeof facebook_handlers / sizeof facebook_handlers[0],
    .reads = facebook_reads,
    .read_count = sizeof facebook_reads / sizeof facebook_reads[0],
    .selectors = facebook_selectors,
    .selector_count = sizeof facebook_selectors / sizeof facebook_selectors[0],
    .state_bytes = sizeof(facebook_state),
    .scratch_bytes = sizeof(facebook_scratch),
};

const posting_content_state *facebook_read_content(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posting_content_state));
}

const chan_sends_state *facebook_read_sends(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(chan_sends_state));
}

const facebook_book *facebook_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(facebook_book));
}

unsigned char *facebook_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool facebook_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *facebook_emit_refusal(ev_out *out, const channels_refusal_text *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_REFUSAL_TEXT, CHANNELS_REFUSAL_TEXT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
