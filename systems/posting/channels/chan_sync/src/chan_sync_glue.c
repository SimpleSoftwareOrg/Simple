#include <stddef.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

static void chan_sync_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    chan_sync_on_clock_tick(view, head, &event, out);
}

static void chan_sync_thunk_outcall_done(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    chan_sync_on_outcall_done(view, head, &event, out);
}

static void chan_sync_thunk_rt_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    chan_sync_on_rt_started(view, head, &event, out);
}

static void chan_sync_thunk_switch_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    channels_switch_set event;
    memcpy(&event, payload, sizeof event);
    chan_sync_on_switch_set(view, head, &event, out);
}

static void chan_sync_thunk_pub_due(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    editorial_pub_due event;
    memcpy(&event, payload, sizeof event);
    chan_sync_on_pub_due(view, head, &event, out);
}

static void chan_sync_thunk_channel_desc(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    editorial_channel_desc event;
    memcpy(&event, payload, sizeof event);
    chan_sync_on_channel_desc(view, head, &event, out);
}

static void chan_sync_thunk_channel_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    editorial_channel_set event;
    memcpy(&event, payload, sizeof event);
    chan_sync_on_channel_set(view, head, &event, out);
}

static void chan_sync_thunk_pub_follow(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    editorial_pub_follow_op event;
    memcpy(&event, payload, sizeof event);
    chan_sync_on_pub_follow(view, head, &event, out);
}

static void chan_sync_thunk_picture_said(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    channels_picture_said event;
    memcpy(&event, payload, sizeof event);
    chan_sync_on_picture_said(view, head, &event, out);
}

static void chan_sync_thunk_store_seen(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    channels_store_seen event;
    memcpy(&event, payload, sizeof event);
    chan_sync_on_store_seen(view, head, &event, out);
}

static void chan_sync_book_thunk_store_seen(void *state, const ev_head *head, const unsigned char *payload) {
    channels_store_seen event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_store_seen(state, head, &event);
}

static void chan_sync_book_thunk_account(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_account event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_account(state, head, &event);
}

static void chan_sync_book_thunk_picture_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    channels_picture_wanted event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_picture_wanted(state, head, &event);
}

static void chan_sync_book_thunk_picture_said(void *state, const ev_head *head, const unsigned char *payload) {
    channels_picture_said event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_picture_said(state, head, &event);
}

static void chan_sync_book_thunk_switch_set(void *state, const ev_head *head, const unsigned char *payload) {
    channels_switch_set event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_switch_set(state, head, &event);
}

static void chan_sync_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    channels_started event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_started(state, head, &event);
}

static void chan_sync_book_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    channels_ended event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    chan_sync_book_on_ended(state, head, &event, tail);
}

static void chan_sync_book_thunk_carousel_item_ready(void *state, const ev_head *head,
                                                     const unsigned char *payload) {
    channels_carousel_item_ready event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    chan_sync_book_on_carousel_item_ready(state, head, &event, tail);
}

static void chan_sync_book_thunk_quota_read(void *state, const ev_head *head, const unsigned char *payload) {
    channels_quota_read event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_quota_read(state, head, &event);
}

static void chan_sync_book_thunk_quota_failed(void *state, const ev_head *head, const unsigned char *payload) {
    channels_quota_failed event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_quota_failed(state, head, &event);
}

static void chan_sync_book_thunk_check_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    channels_check_wanted event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_check_wanted(state, head, &event);
}

static void chan_sync_book_thunk_check_result(void *state, const ev_head *head, const unsigned char *payload) {
    channels_check_result event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    chan_sync_book_on_check_result(state, head, &event, tail);
}

static void chan_sync_book_thunk_alert(void *state, const ev_head *head, const unsigned char *payload) {
    channels_alert event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_alert(state, head, &event);
}

static void chan_sync_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_clock_tick(state, head, &event);
}

static void chan_sync_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_clock_wake(state, head, &event);
}

static void chan_sync_book_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_rt_started(state, head, &event);
}

static void chan_sync_book_thunk_pub_due(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_due event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_pub_due(state, head, &event);
}

static void chan_sync_book_thunk_channel_desc(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_desc event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_channel_desc(state, head, &event);
}

static void chan_sync_book_thunk_channel_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_set event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_channel_set(state, head, &event);
}

static void chan_sync_book_thunk_pub_follow(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_op event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    chan_sync_book_on_pub_follow(state, head, &event, tail);
}

static void chan_sync_book_thunk_missed_limit(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_missed_limit_set event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_missed_limit(state, head, &event);
}

static void chan_sync_book_thunk_follow_alert(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_alert event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_follow_alert(state, head, &event);
}

static void chan_sync_book_thunk_outcall_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_outcall_done(state, head, &event);
}

static void chan_sync_book_thunk_outcall_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    chan_sync_book_on_outcall_go(state, head, &event);
}

static const ev_entry *const chan_sync_slots[] = {
    &editorial_pub_due_entry,
    &editorial_channel_desc_entry,
    &editorial_channel_set_entry,
    &editorial_pub_follow_op_entry,
    &editorial_missed_limit_set_entry,
    &editorial_pub_follow_alert_entry,
    &editorial_channel_account_entry,
};

static const ev_emit chan_sync_tick_emits[] = {
    {.kind = CHANNELS_STARTED, .most = CHANNELS_CHANNELS_MAX, .entry = &channels_started_entry},
    {.kind = CHANNELS_OUTCALL_WANT, .most = CHANNELS_CHANNELS_MAX, .entry = &outcall_want_entry},
    {.kind = CHANNELS_REFUSAL_TEXT, .most = 1, .entry = &channels_refusal_text_entry},
    {.kind = CHANNELS_ENDED, .most = 2, .entry = &channels_ended_entry},
    {.kind = CHANNELS_ALERT, .most = 1, .entry = &channels_alert_entry},
    {.kind = CHANNELS_PICTURE_WANTED, .most = CHANNELS_CHANNELS_MAX, .entry = &channels_picture_wanted_entry},
    {.kind = CHANNELS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit chan_sync_done_emits[] = {
    {.kind = CHANNELS_ENDED, .most = 1, .entry = &channels_ended_entry},
    {.kind = CHANNELS_CAROUSEL_ITEM_READY, .most = 1, .entry = &channels_carousel_item_ready_entry},
    {.kind = CHANNELS_QUOTA_READ, .most = 1, .entry = &channels_quota_read_entry},
    {.kind = CHANNELS_QUOTA_FAILED, .most = 1, .entry = &channels_quota_failed_entry},
    {.kind = CHANNELS_CHECK_WANTED, .most = 1, .entry = &channels_check_wanted_entry},
    {.kind = CHANNELS_CHECK_RESULT, .most = 1, .entry = &channels_check_result_entry},
    {.kind = CHANNELS_ALERT, .most = 1, .entry = &channels_alert_entry}, {.kind = CHANNELS_STORY_REFUSED, .most = 1, .entry = &channels_story_refused_entry},
    {.kind = CHANNELS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit chan_sync_start_emits[] = {
    {.kind = CHANNELS_ENDED, .most = CHANNELS_CHANNELS_MAX, .entry = &channels_ended_entry},
    {.kind = CHANNELS_CHECK_WANTED, .most = CHANNELS_CHANNELS_MAX, .entry = &channels_check_wanted_entry},
    {.kind = CHANNELS_ALERT, .most = CHANNELS_CHANNELS_MAX, .entry = &channels_alert_entry},
    {.kind = CHANNELS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit chan_sync_wake_emits[] = {
    {.kind = CHANNELS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler chan_sync_handlers[] = {
    {.kind = CHANNELS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = chan_sync_thunk_clock_tick, .emits = chan_sync_tick_emits, .emit_count = 7},
    {.kind = CHANNELS_PICTURE_SAID, .least = sizeof(channels_picture_said), .entry = &channels_picture_said_entry,
     .handle = chan_sync_thunk_picture_said, .emits = chan_sync_wake_emits, .emit_count = 1},
    {.kind = CHANNELS_STORE_SEEN, .least = sizeof(channels_store_seen), .entry = &channels_store_seen_entry,
     .handle = chan_sync_thunk_store_seen, .emits = chan_sync_wake_emits, .emit_count = 1},
    {.kind = CHANNELS_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = chan_sync_thunk_outcall_done, .emits = chan_sync_done_emits, .emit_count = 9},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = chan_sync_thunk_rt_started, .emits = chan_sync_start_emits, .emit_count = 4},
    {.kind = CHANNELS_SWITCH_SET, .least = sizeof(channels_switch_set), .entry = &channels_switch_set_entry,
     .handle = chan_sync_thunk_switch_set, .emits = chan_sync_wake_emits, .emit_count = 1},
    {.kind = CHAN_SYNC_SLOT_PUB_DUE, .least = sizeof(editorial_pub_due), .entry = &editorial_pub_due_entry,
     .handle = chan_sync_thunk_pub_due, .emits = chan_sync_wake_emits, .emit_count = 1},
    {.kind = CHAN_SYNC_SLOT_CHANNEL_DESC, .least = sizeof(editorial_channel_desc),
     .entry = &editorial_channel_desc_entry, .handle = chan_sync_thunk_channel_desc,
     .emits = chan_sync_wake_emits, .emit_count = 1},
    {.kind = CHAN_SYNC_SLOT_CHANNEL_SET, .least = sizeof(editorial_channel_set),
     .entry = &editorial_channel_set_entry, .handle = chan_sync_thunk_channel_set,
     .emits = chan_sync_wake_emits, .emit_count = 1},
    {.kind = CHAN_SYNC_SLOT_PUB_FOLLOW, .least = sizeof(editorial_pub_follow_op),
     .entry = &editorial_pub_follow_op_entry, .handle = chan_sync_thunk_pub_follow,
     .emits = chan_sync_wake_emits, .emit_count = 1},
};

static const ev_fold chan_sync_book_folds[] = {
    {.kind = CHANNELS_PICTURE_WANTED, .least = sizeof(channels_picture_wanted),
     .entry = &channels_picture_wanted_entry, .fold = chan_sync_book_thunk_picture_wanted},
    {.kind = CHANNELS_PICTURE_SAID, .least = sizeof(channels_picture_said),
     .entry = &channels_picture_said_entry, .fold = chan_sync_book_thunk_picture_said},
    {.kind = CHANNELS_STORE_SEEN, .least = sizeof(channels_store_seen),
     .entry = &channels_store_seen_entry, .fold = chan_sync_book_thunk_store_seen},
    {.kind = CHANNELS_OUTCALL_DONE, .least = sizeof(outcall_done),
     .entry = &outcall_done_entry, .fold = chan_sync_book_thunk_outcall_done},
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go),
     .entry = &outcall_go_entry, .fold = chan_sync_book_thunk_outcall_go},
    {.kind = CHANNELS_SWITCH_SET, .least = sizeof(channels_switch_set),
     .entry = &channels_switch_set_entry, .fold = chan_sync_book_thunk_switch_set},
    {.kind = CHANNELS_STARTED, .least = sizeof(channels_started),
     .entry = &channels_started_entry, .fold = chan_sync_book_thunk_started},
    {.kind = CHANNELS_ENDED, .least = sizeof(channels_ended),
     .entry = &channels_ended_entry, .fold = chan_sync_book_thunk_ended},
    {.kind = CHANNELS_CAROUSEL_ITEM_READY, .least = sizeof(channels_carousel_item_ready),
     .entry = &channels_carousel_item_ready_entry, .fold = chan_sync_book_thunk_carousel_item_ready},
    {.kind = CHANNELS_QUOTA_READ, .least = sizeof(channels_quota_read),
     .entry = &channels_quota_read_entry, .fold = chan_sync_book_thunk_quota_read},
    {.kind = CHANNELS_QUOTA_FAILED, .least = sizeof(channels_quota_failed),
     .entry = &channels_quota_failed_entry, .fold = chan_sync_book_thunk_quota_failed},
    {.kind = CHANNELS_CHECK_WANTED, .least = sizeof(channels_check_wanted),
     .entry = &channels_check_wanted_entry, .fold = chan_sync_book_thunk_check_wanted},
    {.kind = CHANNELS_CHECK_RESULT, .least = sizeof(channels_check_result),
     .entry = &channels_check_result_entry, .fold = chan_sync_book_thunk_check_result},
    {.kind = CHANNELS_ALERT, .least = sizeof(channels_alert),
     .entry = &channels_alert_entry, .fold = chan_sync_book_thunk_alert},
    {.kind = CHANNELS_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = chan_sync_book_thunk_clock_tick},
    {.kind = CHANNELS_CLOCK_WAKE, .least = sizeof(clock_wake),
     .entry = &clock_wake_entry, .fold = chan_sync_book_thunk_clock_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
     .entry = &ev_rt_started_entry, .fold = chan_sync_book_thunk_rt_started},
    {.kind = CHAN_SYNC_SLOT_PUB_DUE, .least = sizeof(editorial_pub_due),
     .entry = &editorial_pub_due_entry, .fold = chan_sync_book_thunk_pub_due},
    {.kind = CHAN_SYNC_SLOT_CHANNEL_DESC, .least = sizeof(editorial_channel_desc),
     .entry = &editorial_channel_desc_entry, .fold = chan_sync_book_thunk_channel_desc},
    {.kind = CHAN_SYNC_SLOT_CHANNEL_SET, .least = sizeof(editorial_channel_set),
     .entry = &editorial_channel_set_entry, .fold = chan_sync_book_thunk_channel_set},
    {.kind = CHAN_SYNC_SLOT_PUB_FOLLOW, .least = sizeof(editorial_pub_follow_op),
     .entry = &editorial_pub_follow_op_entry, .fold = chan_sync_book_thunk_pub_follow},
    {.kind = CHAN_SYNC_SLOT_MISSED_LIMIT, .least = sizeof(editorial_missed_limit_set),
     .entry = &editorial_missed_limit_set_entry, .fold = chan_sync_book_thunk_missed_limit},
    {.kind = CHAN_SYNC_SLOT_FOLLOW_ALERT, .least = sizeof(editorial_pub_follow_alert),
     .entry = &editorial_pub_follow_alert_entry, .fold = chan_sync_book_thunk_follow_alert},
    {.kind = CHAN_SYNC_SLOT_ACCOUNT, .least = sizeof(editorial_channel_account),
     .entry = &editorial_channel_account_entry, .fold = chan_sync_book_thunk_account},
};

static const ev_selector chan_sync_selectors[] = {
    {.name = "channels.sync", .offset = offsetof(chan_sync_state, book), .bytes = sizeof(chan_sync_book),
     .folds = chan_sync_book_folds, .fold_count = sizeof chan_sync_book_folds / sizeof chan_sync_book_folds[0]},
};

static const ev_read chan_sync_reads[] = {
    {.selector = "channels.sync", .bytes = sizeof(chan_sync_book)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
};

const ev_module chan_sync_module = {
    .name = "channels.sync",
    .handlers = chan_sync_handlers,
    .handler_count = sizeof chan_sync_handlers / sizeof chan_sync_handlers[0],
    .reads = chan_sync_reads,
    .read_count = sizeof chan_sync_reads / sizeof chan_sync_reads[0],
    .selectors = chan_sync_selectors,
    .selector_count = 1,
    .slots = chan_sync_slots,
    .slot_count = sizeof chan_sync_slots / sizeof chan_sync_slots[0],
    .state_bytes = sizeof(chan_sync_state),
    .scratch_bytes = CHAN_SYNC_SCRATCH_BYTES,
};

const chan_sync_book *chan_sync_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(chan_sync_book));
}

const posting_content_state *chan_sync_read_content(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(posting_content_state));
}

bool chan_sync_emit_started(ev_out *out, const channels_started *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool chan_sync_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *chan_sync_emit_ended(ev_out *out, const channels_ended *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_ENDED, CHANNELS_ENDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool chan_sync_emit_picture_wanted(ev_out *out, const channels_picture_wanted *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_PICTURE_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *chan_sync_emit_refusal_text(ev_out *out, const channels_refusal_text *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_REFUSAL_TEXT, CHANNELS_REFUSAL_TEXT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *chan_sync_emit_carousel_item_ready(ev_out *out, const channels_carousel_item_ready *event,
                                                  uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_CAROUSEL_ITEM_READY,
                                        CHANNELS_CAROUSEL_ITEM_READY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool chan_sync_emit_quota_read(ev_out *out, const channels_quota_read *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_QUOTA_READ, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool chan_sync_emit_quota_failed(ev_out *out, const channels_quota_failed *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_QUOTA_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool chan_sync_emit_check_wanted(ev_out *out, const channels_check_wanted *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_CHECK_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *chan_sync_emit_check_result(ev_out *out, const channels_check_result *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_CHECK_RESULT, CHANNELS_CHECK_RESULT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool chan_sync_emit_alert(ev_out *out, const channels_alert *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_ALERT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
bool chan_sync_emit_refused(ev_out *out, const channels_story_refused *event) { unsigned char *payload = ev_reserve(out, CHANNELS_STORY_REFUSED, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
