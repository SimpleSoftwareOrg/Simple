#include <string.h>

#include "systems/posting/channels/chan_keys/src/chan_keys_internal.h"

static void chan_keys_book_thunk_key_changed(void *state, const ev_head *head, const unsigned char *payload) {
    channels_key_changed event;
    memcpy(&event, payload, sizeof event);
    chan_keys_book_on_key_changed(state, head, &event);
}

static void chan_keys_book_thunk_key_page(void *state, const ev_head *head, const unsigned char *payload) {
    channels_key_page event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    chan_keys_book_on_key_page(state, head, &event, tail);
}

static void chan_keys_book_thunk_store_seen(void *state, const ev_head *head, const unsigned char *payload) {
    channels_store_seen event;
    memcpy(&event, payload, sizeof event);
    chan_keys_book_on_store_seen(state, head, &event);
}

static void chan_keys_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    chan_keys_on_call_asked(view, head, &event, out);
}

static const ev_emit chan_keys_call_asked_emits[] = {
    {.kind = CHANNELS_SETUP_AUDITED, .most = 1, .entry = &channels_setup_audited_entry},
    {.kind = CHANNELS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler chan_keys_handlers[] = {
    {.kind = CHANNELS_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = chan_keys_thunk_call_asked, .emits = chan_keys_call_asked_emits,
     .emit_count = sizeof chan_keys_call_asked_emits / sizeof chan_keys_call_asked_emits[0]},
};

static const ev_fold chan_keys_book_folds[] = {
    {.kind = CHANNELS_KEY_CHANGED, .least = sizeof(channels_key_changed), .entry = &channels_key_changed_entry,
     .fold = chan_keys_book_thunk_key_changed},
    {.kind = CHANNELS_KEY_PAGE, .least = sizeof(channels_key_page), .entry = &channels_key_page_entry,
     .fold = chan_keys_book_thunk_key_page},
    {.kind = CHANNELS_STORE_SEEN, .least = sizeof(channels_store_seen), .entry = &channels_store_seen_entry,
     .fold = chan_keys_book_thunk_store_seen},
};

static const ev_selector chan_keys_selectors[] = {
    {.name = "channels.keys", .offset = 0, .bytes = sizeof(chan_keys_state), .folds = chan_keys_book_folds,
     .fold_count = sizeof chan_keys_book_folds / sizeof chan_keys_book_folds[0]},
};

static const ev_read chan_keys_reads[] = {
    {.selector = "channels.keys", .bytes = sizeof(chan_keys_state)},
    {.selector = "channels.setup_owners", .bytes = sizeof(chan_setup_state)},
};

const ev_module chan_keys_module = {
    .name = "channels.chan_keys",
    .handlers = chan_keys_handlers,
    .handler_count = sizeof chan_keys_handlers / sizeof chan_keys_handlers[0],
    .reads = chan_keys_reads,
    .read_count = sizeof chan_keys_reads / sizeof chan_keys_reads[0],
    .selectors = chan_keys_selectors,
    .selector_count = sizeof chan_keys_selectors / sizeof chan_keys_selectors[0],
    .state_bytes = sizeof(chan_keys_state),
    .scratch_bytes = sizeof(chan_keys_scratch),
};

const chan_keys_state *chan_keys_read_own(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(chan_keys_state));
}

const chan_setup_state *chan_keys_read_owners(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(chan_setup_state));
}

bool chan_keys_emit_setup_audited(ev_out *out, const channels_setup_audited *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_SETUP_AUDITED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *chan_keys_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
