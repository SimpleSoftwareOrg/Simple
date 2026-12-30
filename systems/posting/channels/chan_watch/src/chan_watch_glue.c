#include <stddef.h>
#include <string.h>

#include "systems/posting/channels/chan_watch/src/chan_watch_glue.h"

static void chan_watch_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_clock_tick(view, head, &event, out);
}

static void chan_watch_thunk_outcall_done(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_outcall_done(view, head, &event, out);
}

static void chan_watch_thunk_rt_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_rt_started(view, head, &event, out);
}

static void chan_watch_thunk_watch_config(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    channels_watch_config event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_watch_config(view, head, &event, out);
}

static void chan_watch_thunk_watch_until_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    channels_watch_until_set event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_watch_until_set(view, head, &event, out);
}

static void chan_watch_thunk_channels_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    channels_started event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_channels_started(view, head, &event, out);
}

static void chan_watch_thunk_channels_ended(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    channels_ended event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_channels_ended(view, head, &event, out);
}

static void chan_watch_thunk_pub_live(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                 ev_out *out) {
    editorial_pub_live event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_pub_live(view, head, &event, out);
}

static void chan_watch_thunk_pub_failed(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    editorial_pub_failed event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_pub_failed(view, head, &event, out);
}

static void chan_watch_thunk_post_withdrawn(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    editorial_post_withdrawn event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_post_withdrawn(view, head, &event, out);
}

static void chan_watch_thunk_pub_due(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                ev_out *out) {
    editorial_pub_due event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_pub_due(view, head, &event, out);
}

static void chan_watch_thunk_channel_desc(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    editorial_channel_desc event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_channel_desc(view, head, &event, out);
}

static void chan_watch_thunk_channel_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    editorial_channel_set event;
    memcpy(&event, payload, sizeof event);
    chan_watch_on_channel_set(view, head, &event, out);
}

static void chan_watch_book_thunk_watch_config(void *state, const ev_head *head, const unsigned char *payload) {
    channels_watch_config event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_watch_config(state, head, &event);
}

static void chan_watch_book_thunk_watch_started(void *state, const ev_head *head, const unsigned char *payload) {
    channels_watch_started event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_watch_started(state, head, &event);
}

static void chan_watch_book_thunk_watch_until_set(void *state, const ev_head *head, const unsigned char *payload) {
    channels_watch_until_set event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_watch_until_set(state, head, &event);
}

static void chan_watch_book_thunk_confirmed(void *state, const ev_head *head, const unsigned char *payload) {
    channels_confirmed event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    chan_watch_book_on_confirmed(state, head, &event, tail);
}

static void chan_watch_book_thunk_gone(void *state, const ev_head *head, const unsigned char *payload) {
    channels_gone event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_gone(state, head, &event);
}

static void chan_watch_book_thunk_rejected_after(void *state, const ev_head *head, const unsigned char *payload) {
    channels_rejected_after event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    chan_watch_book_on_rejected_after(state, head, &event, tail);
}

static void chan_watch_book_thunk_alert(void *state, const ev_head *head, const unsigned char *payload) {
    channels_alert event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_alert(state, head, &event);
}

static void chan_watch_book_thunk_channels_started(void *state, const ev_head *head, const unsigned char *payload) {
    channels_started event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_channels_started(state, head, &event);
}

static void chan_watch_book_thunk_channels_ended(void *state, const ev_head *head, const unsigned char *payload) {
    channels_ended event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_channels_ended(state, head, &event);
}

static void chan_watch_book_thunk_outcall_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_outcall_done(state, head, &event);
}

static void chan_watch_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_clock_tick(state, head, &event);
}

static void chan_watch_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_clock_wake(state, head, &event);
}

static void chan_watch_book_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_rt_started(state, head, &event);
}

static void chan_watch_book_thunk_pub_live(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_live event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    chan_watch_book_on_pub_live(state, head, &event, tail);
}

static void chan_watch_book_thunk_pub_failed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_failed event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_pub_failed(state, head, &event);
}

static void chan_watch_book_thunk_post_withdrawn(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_withdrawn event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_post_withdrawn(state, head, &event);
}

static void chan_watch_book_thunk_pub_due(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_due event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_pub_due(state, head, &event);
}

static void chan_watch_book_thunk_channel_desc(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_desc event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_channel_desc(state, head, &event);
}

static void chan_watch_book_thunk_channel_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_set event;
    memcpy(&event, payload, sizeof event);
    chan_watch_book_on_channel_set(state, head, &event);
}

static const ev_entry *const chan_watch_slots[] = {
    &editorial_pub_live_entry,
    &editorial_pub_failed_entry,
    &editorial_post_withdrawn_entry,
    &editorial_pub_due_entry,
    &editorial_channel_desc_entry,
    &editorial_channel_set_entry,
};

static const ev_emit chan_watch_tick_emits[] = {
    {.kind = CHANNELS_WATCH_STARTED, .most = CHAN_WATCH_MAX_PER_TICK, .entry = &channels_watch_started_entry},
    {.kind = CHANNELS_OUTCALL_WANT, .most = CHAN_WATCH_MAX_PER_TICK, .entry = &outcall_want_entry},
    {.kind = CHANNELS_GONE, .most = CHAN_WATCH_MAX_PER_TICK, .entry = &channels_gone_entry},
    {.kind = CHANNELS_ALERT, .most = CHAN_WATCH_MAX_PER_TICK, .entry = &channels_alert_entry},
    {.kind = CHANNELS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit chan_watch_done_emits[] = {
    {.kind = CHANNELS_CONFIRMED, .most = 1, .entry = &channels_confirmed_entry},
    {.kind = CHANNELS_GONE, .most = 1, .entry = &channels_gone_entry},
    {.kind = CHANNELS_REJECTED_AFTER, .most = 1, .entry = &channels_rejected_after_entry},
    {.kind = CHANNELS_ALERT, .most = 1, .entry = &channels_alert_entry},
    {.kind = CHANNELS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit chan_watch_wake_emits[] = {
    {.kind = CHANNELS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler chan_watch_handlers[] = {
    {.kind = CHANNELS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = chan_watch_thunk_clock_tick, .emits = chan_watch_tick_emits, .emit_count = 5},
    {.kind = CHANNELS_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = chan_watch_thunk_outcall_done, .emits = chan_watch_done_emits, .emit_count = 5},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = chan_watch_thunk_rt_started, .emits = chan_watch_wake_emits, .emit_count = 1},
    {.kind = CHANNELS_WATCH_CONFIG, .least = sizeof(channels_watch_config), .entry = &channels_watch_config_entry,
     .handle = chan_watch_thunk_watch_config, .emits = chan_watch_wake_emits, .emit_count = 1},
    {.kind = CHANNELS_WATCH_UNTIL_SET, .least = sizeof(channels_watch_until_set),
     .entry = &channels_watch_until_set_entry, .handle = chan_watch_thunk_watch_until_set,
     .emits = chan_watch_wake_emits, .emit_count = 1},
    {.kind = CHANNELS_STARTED, .least = sizeof(channels_started), .entry = &channels_started_entry,
     .handle = chan_watch_thunk_channels_started, .emits = chan_watch_wake_emits, .emit_count = 1},
    {.kind = CHANNELS_ENDED, .least = sizeof(channels_ended), .entry = &channels_ended_entry,
     .handle = chan_watch_thunk_channels_ended, .emits = chan_watch_wake_emits, .emit_count = 1},
    {.kind = CHAN_WATCH_SLOT_PUB_LIVE, .least = sizeof(editorial_pub_live), .entry = &editorial_pub_live_entry,
     .handle = chan_watch_thunk_pub_live, .emits = chan_watch_wake_emits, .emit_count = 1},
    {.kind = CHAN_WATCH_SLOT_PUB_FAILED, .least = sizeof(editorial_pub_failed), .entry = &editorial_pub_failed_entry,
     .handle = chan_watch_thunk_pub_failed, .emits = chan_watch_wake_emits, .emit_count = 1},
    {.kind = CHAN_WATCH_SLOT_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn),
     .entry = &editorial_post_withdrawn_entry, .handle = chan_watch_thunk_post_withdrawn,
     .emits = chan_watch_wake_emits, .emit_count = 1},
    {.kind = CHAN_WATCH_SLOT_PUB_DUE, .least = sizeof(editorial_pub_due), .entry = &editorial_pub_due_entry,
     .handle = chan_watch_thunk_pub_due, .emits = chan_watch_wake_emits, .emit_count = 1},
    {.kind = CHAN_WATCH_SLOT_CHANNEL_DESC, .least = sizeof(editorial_channel_desc),
     .entry = &editorial_channel_desc_entry, .handle = chan_watch_thunk_channel_desc,
     .emits = chan_watch_wake_emits, .emit_count = 1},
    {.kind = CHAN_WATCH_SLOT_CHANNEL_SET, .least = sizeof(editorial_channel_set),
     .entry = &editorial_channel_set_entry, .handle = chan_watch_thunk_channel_set,
     .emits = chan_watch_wake_emits, .emit_count = 1},
};

static const ev_fold chan_watch_book_folds[] = {
    {.kind = CHANNELS_WATCH_CONFIG, .least = sizeof(channels_watch_config),
     .entry = &channels_watch_config_entry, .fold = chan_watch_book_thunk_watch_config},
    {.kind = CHANNELS_WATCH_STARTED, .least = sizeof(channels_watch_started),
     .entry = &channels_watch_started_entry, .fold = chan_watch_book_thunk_watch_started},
    {.kind = CHANNELS_WATCH_UNTIL_SET, .least = sizeof(channels_watch_until_set),
     .entry = &channels_watch_until_set_entry, .fold = chan_watch_book_thunk_watch_until_set},
    {.kind = CHANNELS_CONFIRMED, .least = sizeof(channels_confirmed),
     .entry = &channels_confirmed_entry, .fold = chan_watch_book_thunk_confirmed},
    {.kind = CHANNELS_GONE, .least = sizeof(channels_gone),
     .entry = &channels_gone_entry, .fold = chan_watch_book_thunk_gone},
    {.kind = CHANNELS_REJECTED_AFTER, .least = sizeof(channels_rejected_after),
     .entry = &channels_rejected_after_entry, .fold = chan_watch_book_thunk_rejected_after},
    {.kind = CHANNELS_ALERT, .least = sizeof(channels_alert),
     .entry = &channels_alert_entry, .fold = chan_watch_book_thunk_alert},
    {.kind = CHANNELS_STARTED, .least = sizeof(channels_started),
     .entry = &channels_started_entry, .fold = chan_watch_book_thunk_channels_started},
    {.kind = CHANNELS_ENDED, .least = sizeof(channels_ended),
     .entry = &channels_ended_entry, .fold = chan_watch_book_thunk_channels_ended},
    {.kind = CHANNELS_OUTCALL_DONE, .least = sizeof(outcall_done),
     .entry = &outcall_done_entry, .fold = chan_watch_book_thunk_outcall_done},
    {.kind = CHANNELS_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = chan_watch_book_thunk_clock_tick},
    {.kind = CHANNELS_CLOCK_WAKE, .least = sizeof(clock_wake),
     .entry = &clock_wake_entry, .fold = chan_watch_book_thunk_clock_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
     .entry = &ev_rt_started_entry, .fold = chan_watch_book_thunk_rt_started},
    {.kind = CHAN_WATCH_SLOT_PUB_LIVE, .least = sizeof(editorial_pub_live),
     .entry = &editorial_pub_live_entry, .fold = chan_watch_book_thunk_pub_live},
    {.kind = CHAN_WATCH_SLOT_PUB_FAILED, .least = sizeof(editorial_pub_failed),
     .entry = &editorial_pub_failed_entry, .fold = chan_watch_book_thunk_pub_failed},
    {.kind = CHAN_WATCH_SLOT_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn),
     .entry = &editorial_post_withdrawn_entry, .fold = chan_watch_book_thunk_post_withdrawn},
    {.kind = CHAN_WATCH_SLOT_PUB_DUE, .least = sizeof(editorial_pub_due),
     .entry = &editorial_pub_due_entry, .fold = chan_watch_book_thunk_pub_due},
    {.kind = CHAN_WATCH_SLOT_CHANNEL_DESC, .least = sizeof(editorial_channel_desc),
     .entry = &editorial_channel_desc_entry, .fold = chan_watch_book_thunk_channel_desc},
    {.kind = CHAN_WATCH_SLOT_CHANNEL_SET, .least = sizeof(editorial_channel_set),
     .entry = &editorial_channel_set_entry, .fold = chan_watch_book_thunk_channel_set},
};

static const ev_selector chan_watch_selectors[] = {
    {.name = "channels.watch", .offset = offsetof(chan_watch_state, book), .bytes = sizeof(chan_watch_book),
     .folds = chan_watch_book_folds, .fold_count = sizeof chan_watch_book_folds / sizeof chan_watch_book_folds[0]},
};

static const ev_read chan_watch_reads[] = {
    {.selector = "channels.watch", .bytes = sizeof(chan_watch_book)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "channels.sync", .bytes = sizeof(chan_sync_book)},
};

const ev_module chan_watch_module = {
    .name = "channels.watch",
    .handlers = chan_watch_handlers,
    .handler_count = sizeof chan_watch_handlers / sizeof chan_watch_handlers[0],
    .reads = chan_watch_reads,
    .read_count = 3,
    .selectors = chan_watch_selectors,
    .selector_count = 1,
    .slots = chan_watch_slots,
    .slot_count = sizeof chan_watch_slots / sizeof chan_watch_slots[0],
    .state_bytes = sizeof(chan_watch_state),
    .scratch_bytes = CHAN_WATCH_SCRATCH_BYTES,
};

const chan_sync_book *chan_watch_read_sync(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(chan_sync_book));
}

const chan_watch_book *chan_watch_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(chan_watch_book));
}

const posting_content_state *chan_watch_read_content(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(posting_content_state));
}

bool chan_watch_emit_started(ev_out *out, const channels_watch_started *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_WATCH_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool chan_watch_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *chan_watch_emit_confirmed(ev_out *out, const channels_confirmed *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_CONFIRMED, CHANNELS_CONFIRMED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool chan_watch_emit_gone(ev_out *out, const channels_gone *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_GONE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *chan_watch_emit_rejected_after(ev_out *out, const channels_rejected_after *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_REJECTED_AFTER, CHANNELS_REJECTED_AFTER_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool chan_watch_emit_alert(ev_out *out, const channels_alert *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_ALERT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
