#include <stddef.h>
#include <string.h>

#include "systems/posting/channels/chan_setup/src/chan_setup_internal.h"

static void chan_setup_owners_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    chan_setup_owners_on_added(state, head, &event, tail);
}

static void chan_setup_owners_thunk_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    chan_setup_owners_on_email_set(state, head, &event, tail);
}

static void chan_setup_owners_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    chan_setup_owners_on_removed(state, head, &event);
}

static void chan_setup_owners_thunk_owners_seeded(void *state, const ev_head *head, const unsigned char *payload) {
    people_owners_seeded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    chan_setup_owners_on_owners_seeded(state, head, &event, tail);
}

static void chan_setup_owners_thunk_audited(void *state, const ev_head *head, const unsigned char *payload) {
    channels_setup_audited event;
    memcpy(&event, payload, sizeof event);
    chan_setup_owners_on_audited(state, head, &event);
}

static void chan_setup_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    chan_setup_on_call_asked(view, head, &event, out);
}

static void chan_setup_thunk_channel_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_channel_set event;
    memcpy(&event, payload, sizeof event);
    chan_setup_on_channel_set(view, head, &event, out);
}

static void chan_setup_thunk_channel_desc(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_channel_desc event;
    memcpy(&event, payload, sizeof event);
    chan_setup_on_channel_desc(view, head, &event, out);
}

static void chan_setup_thunk_switch_agreed(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    editorial_switch_agreed event;
    memcpy(&event, payload, sizeof event);
    chan_setup_on_switch_agreed(view, head, &event, out);
}

static const ev_emit chan_setup_call_asked_emits[] = {
    {.kind = CHANNELS_SWITCH_SET, .most = 1, .entry = &channels_switch_set_entry},
    {.kind = CHANNELS_SWITCH_ASKED, .most = 1, .entry = &channels_switch_asked_entry},
    {.kind = CHANNELS_WATCH_CONFIG, .most = 1, .entry = &channels_watch_config_entry},
    {.kind = CHANNELS_WATCH_UNTIL_SET, .most = 1, .entry = &channels_watch_until_set_entry},
    {.kind = CHANNELS_SETUP_AUDITED, .most = 1, .entry = &channels_setup_audited_entry},
    {.kind = CHANNELS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_emit chan_setup_switch_agreed_emits[] = {
    {.kind = CHANNELS_SWITCH_SET, .most = 1, .entry = &channels_switch_set_entry},
    {.kind = CHANNELS_SETUP_AUDITED, .most = 1, .entry = &channels_setup_audited_entry},
    {.kind = CHANNELS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_emit chan_setup_switch_off_emits[] = {
    {.kind = CHANNELS_SWITCH_SET, .most = 1, .entry = &channels_switch_set_entry},
};

static const ev_handler chan_setup_handlers[] = {
    {.kind = CHANNELS_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = chan_setup_thunk_call_asked, .emits = chan_setup_call_asked_emits,
     .emit_count = sizeof chan_setup_call_asked_emits / sizeof chan_setup_call_asked_emits[0]},
    {.kind = EDITORIAL_SWITCH_AGREED, .least = sizeof(editorial_switch_agreed), .entry = &editorial_switch_agreed_entry,
     .handle = chan_setup_thunk_switch_agreed, .emits = chan_setup_switch_agreed_emits,
     .emit_count = sizeof chan_setup_switch_agreed_emits / sizeof chan_setup_switch_agreed_emits[0]},
    {.kind = EDITORIAL_CHANNEL_SET, .least = sizeof(editorial_channel_set), .entry = &editorial_channel_set_entry,
     .handle = chan_setup_thunk_channel_set, .emits = chan_setup_switch_off_emits, .emit_count = 1},
    {.kind = EDITORIAL_CHANNEL_DESC, .least = sizeof(editorial_channel_desc), .entry = &editorial_channel_desc_entry,
     .handle = chan_setup_thunk_channel_desc, .emits = chan_setup_switch_off_emits, .emit_count = 1},
};

static const ev_fold chan_setup_owners_folds[] = {
    {.kind = POSTING_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .fold = chan_setup_owners_thunk_added},
    {.kind = POSTING_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .fold = chan_setup_owners_thunk_email_set},
    {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = chan_setup_owners_thunk_removed},
    {.kind = POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, .least = sizeof(people_owners_seeded),
     .entry = &people_owners_seeded_entry, .fold = chan_setup_owners_thunk_owners_seeded},
    {.kind = CHANNELS_SETUP_AUDITED, .least = sizeof(channels_setup_audited),
     .entry = &channels_setup_audited_entry, .fold = chan_setup_owners_thunk_audited},
};

static const ev_selector chan_setup_selectors[] = {
    {.name = "channels.setup_owners", .offset = 0, .bytes = sizeof(chan_setup_state),
     .folds = chan_setup_owners_folds,
     .fold_count = sizeof chan_setup_owners_folds / sizeof chan_setup_owners_folds[0]},
};

static const ev_read chan_setup_reads[] = {
    {.selector = "channels.setup_owners", .bytes = sizeof(chan_setup_state)},
    {.selector = "channels.sync", .bytes = sizeof(chan_sync_book)},
    {.selector = "channels.watch", .bytes = sizeof(chan_watch_book)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
};

const ev_module chan_setup_module = {
    .name = "channels.chan_setup",
    .handlers = chan_setup_handlers,
    .handler_count = sizeof chan_setup_handlers / sizeof chan_setup_handlers[0],
    .reads = chan_setup_reads,
    .read_count = sizeof chan_setup_reads / sizeof chan_setup_reads[0],
    .selectors = chan_setup_selectors,
    .selector_count = sizeof chan_setup_selectors / sizeof chan_setup_selectors[0],
    .state_bytes = sizeof(chan_setup_state),
    .scratch_bytes = sizeof(chan_setup_scratch),
};

const chan_setup_state *chan_setup_read_owners(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(chan_setup_state));
}

const chan_sync_book *chan_setup_read_sync(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(chan_sync_book));
}

const chan_watch_book *chan_setup_read_watch(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(chan_watch_book));
}

const posting_content_state *chan_setup_read_content(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(posting_content_state));
}

void chan_setup_emit_switch_followed(ev_out *out, const channels_switch_set *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_SWITCH_SET, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

bool chan_setup_emit_switch_set(ev_out *out, const channels_switch_set *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_SWITCH_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void chan_setup_emit_switch_asked(ev_out *out, const channels_switch_asked *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_SWITCH_ASKED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

bool chan_setup_emit_watch_config(ev_out *out, const channels_watch_config *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_WATCH_CONFIG, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool chan_setup_emit_watch_until_set(ev_out *out, const channels_watch_until_set *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_WATCH_UNTIL_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void chan_setup_emit_setup_audited(ev_out *out, const channels_setup_audited *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_SETUP_AUDITED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

unsigned char *chan_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
