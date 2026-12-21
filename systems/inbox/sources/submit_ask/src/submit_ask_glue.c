#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/sources/submit_ask/src/submit_ask_internal.h"


static void submit_ask_thunk_call_asked(const ev_view *view, const ev_head *head,
                                        const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    submit_ask_on_call_asked(view, head, &event, out);
}

static void submit_ask_book_thunk_settings(void *state, const ev_head *head, const unsigned char *payload) {
    sources_submit_settings event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    submit_ask_book_on_settings(state, head, &event, tail);
}

static void submit_ask_book_thunk_seen(void *state, const ev_head *head, const unsigned char *payload) {
    sources_submit_seen event;
    memcpy(&event, payload, sizeof event);
    submit_ask_book_on_seen(state, head, &event);
}

static void submit_ask_book_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    sources_submit_refused event;
    memcpy(&event, payload, sizeof event);
    submit_ask_book_on_refused(state, head, &event);
}

static const ev_emit submit_ask_call_asked_emits[] = {
    {.kind = SOURCES_MESSAGE_READY, .most = 1, .entry = &sources_message_ready_entry},
    {.kind = SOURCES_SUBMIT_SEEN, .most = 1, .entry = &sources_submit_seen_entry},
    {.kind = SOURCES_SUBMIT_REFUSED, .most = 1, .entry = &sources_submit_refused_entry},
    {.kind = SOURCES_SUBMIT_ANSWERED, .most = 1, .entry = &sources_submit_answered_entry},
    {.kind = SOURCES_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler submit_ask_handlers[] = {
    {.kind = SOURCES_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = submit_ask_thunk_call_asked, .emits = submit_ask_call_asked_emits,
     .emit_count = sizeof submit_ask_call_asked_emits / sizeof submit_ask_call_asked_emits[0]},
};

static const ev_fold submit_ask_book_folds[] = {
    {.kind = SOURCES_SUBMIT_SETTINGS, .least = sizeof(sources_submit_settings),
     .entry = &sources_submit_settings_entry, .fold = submit_ask_book_thunk_settings},
    {.kind = SOURCES_SUBMIT_SEEN, .least = sizeof(sources_submit_seen),
     .entry = &sources_submit_seen_entry, .fold = submit_ask_book_thunk_seen},
    {.kind = SOURCES_SUBMIT_REFUSED, .least = sizeof(sources_submit_refused),
     .entry = &sources_submit_refused_entry, .fold = submit_ask_book_thunk_refused},
};

static const ev_selector submit_ask_selectors[] = {
    {.name = "sources.submit_ask", .offset = offsetof(submit_ask_state, book),
     .bytes = sizeof(submit_ask_book), .folds = submit_ask_book_folds,
     .fold_count = sizeof submit_ask_book_folds / sizeof submit_ask_book_folds[0]},
};

static const ev_read submit_ask_reads[] = {
    {.selector = "sources.submit_ask", .bytes = sizeof(submit_ask_book)},
};

const ev_module submit_ask_module = {
    .name = "sources.submit_ask",
    .handlers = submit_ask_handlers,
    .handler_count = sizeof submit_ask_handlers / sizeof submit_ask_handlers[0],
    .reads = submit_ask_reads,
    .read_count = sizeof submit_ask_reads / sizeof submit_ask_reads[0],
    .selectors = submit_ask_selectors,
    .selector_count = sizeof submit_ask_selectors / sizeof submit_ask_selectors[0],
    .state_bytes = sizeof(submit_ask_state),
    .scratch_bytes = sizeof(submit_ask_scratch),
};

const submit_ask_book *submit_ask_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(submit_ask_book));
}

bool submit_ask_emit_message_ready(ev_out *out, const sources_message_ready *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_MESSAGE_READY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool submit_ask_emit_submit_seen(ev_out *out, const sources_submit_seen *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_SUBMIT_SEEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool submit_ask_emit_submit_refused(ev_out *out, const sources_submit_refused *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_SUBMIT_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *submit_ask_emit_submit_answered(ev_out *out, const sources_submit_answered *event,
                                                uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SOURCES_SUBMIT_ANSWERED,
                                        SOURCES_SUBMIT_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *submit_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SOURCES_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
