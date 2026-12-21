#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/sources/hooks_in/src/hooks_in_internal.h"

static void hooks_in_thunk_received(const ev_view *view, const ev_head *head,
                                    const unsigned char *payload, ev_out *out) {
    sources_hook_received event;
    memcpy(&event, payload, sizeof event);
    hooks_in_on_received(view, head, &event, out);
}

static void hooks_in_book_thunk_settings(void *state, const ev_head *head, const unsigned char *payload) {
    sources_hook_settings event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    hooks_in_book_on_settings(state, head, &event, tail);
}

static void hooks_in_book_thunk_enabled_set(void *state, const ev_head *head, const unsigned char *payload) {
    sources_source_enabled_set event;
    memcpy(&event, payload, sizeof event);
    hooks_in_book_on_enabled_set(state, head, &event);
}

static void hooks_in_book_thunk_seen(void *state, const ev_head *head, const unsigned char *payload) {
    sources_hook_seen event;
    memcpy(&event, payload, sizeof event);
    hooks_in_book_on_seen(state, head, &event);
}

static void hooks_in_book_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    sources_hook_ended event;
    memcpy(&event, payload, sizeof event);
    hooks_in_book_on_ended(state, head, &event);
}

static const ev_emit hooks_in_received_emits[] = {
    {.kind = SOURCES_MESSAGE_READY, .most = SOURCES_HOOK_ITEMS_MAX, .entry = &sources_message_ready_entry},
    {.kind = SOURCES_MESSAGE_WINDOW, .most = SOURCES_HOOK_ITEMS_MAX, .entry = &sources_message_window_entry},
    {.kind = SOURCES_TEXT_SPAN, .most = SOURCES_HOOK_ITEMS_MAX, .entry = &sources_text_span_entry},
    {.kind = SOURCES_HOOK_SEEN, .most = SOURCES_HOOK_ITEMS_MAX, .entry = &sources_hook_seen_entry},
    {.kind = SOURCES_RECIPIENT_BLOB_LONG, .most = SOURCES_HOOK_ITEMS_MAX,
     .entry = &sources_recipient_blob_long_entry},
    {.kind = SOURCES_HOOK_ENDED, .most = 1, .entry = &sources_hook_ended_entry},
};

static const ev_handler hooks_in_handlers[] = {
    {.kind = SOURCES_HOOK_RECEIVED, .least = sizeof(sources_hook_received),
     .entry = &sources_hook_received_entry, .handle = hooks_in_thunk_received,
     .emits = hooks_in_received_emits, .emit_count = 6},
};

static const ev_fold hooks_in_book_folds[] = {
    {.kind = SOURCES_HOOK_SETTINGS, .least = sizeof(sources_hook_settings),
     .entry = &sources_hook_settings_entry, .fold = hooks_in_book_thunk_settings},
    {.kind = SOURCES_SOURCE_ENABLED_SET, .least = sizeof(sources_source_enabled_set),
     .entry = &sources_source_enabled_set_entry, .fold = hooks_in_book_thunk_enabled_set},
    {.kind = SOURCES_HOOK_SEEN, .least = sizeof(sources_hook_seen),
     .entry = &sources_hook_seen_entry, .fold = hooks_in_book_thunk_seen},
    {.kind = SOURCES_HOOK_ENDED, .least = sizeof(sources_hook_ended),
     .entry = &sources_hook_ended_entry, .fold = hooks_in_book_thunk_ended},
};

static const ev_selector hooks_in_selectors[] = {
    {.name = "sources.hooks_in", .offset = offsetof(hooks_in_state, book), .bytes = sizeof(hooks_in_book),
     .folds = hooks_in_book_folds, .fold_count = sizeof hooks_in_book_folds / sizeof hooks_in_book_folds[0]},
};

static const ev_read hooks_in_reads[] = {
    {.selector = "sources.hooks_in", .bytes = sizeof(hooks_in_book)},
};

const ev_module hooks_in_module = {
    .name = "sources.hooks_in",
    .handlers = hooks_in_handlers,
    .handler_count = sizeof hooks_in_handlers / sizeof hooks_in_handlers[0],
    .reads = hooks_in_reads,
    .read_count = sizeof hooks_in_reads / sizeof hooks_in_reads[0],
    .selectors = hooks_in_selectors,
    .selector_count = sizeof hooks_in_selectors / sizeof hooks_in_selectors[0],
    .state_bytes = sizeof(hooks_in_state),
    .scratch_bytes = HOOKS_IN_SCRATCH_BYTES,
};

const hooks_in_book *hooks_in_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(hooks_in_book));
}

bool hooks_in_emit_message_ready(ev_out *out, const sources_message_ready *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_MESSAGE_READY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool hooks_in_emit_message_window(ev_out *out, const sources_message_window *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_MESSAGE_WINDOW, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool hooks_in_emit_text_span(ev_out *out, const sources_text_span *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_TEXT_SPAN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool hooks_in_emit_seen(ev_out *out, const sources_hook_seen *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_HOOK_SEEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool hooks_in_emit_recipient_blob_long(ev_out *out, const sources_recipient_blob *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_RECIPIENT_BLOB_LONG, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool hooks_in_emit_ended(ev_out *out, const sources_hook_ended *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_HOOK_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
