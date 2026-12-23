#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"

typedef struct pub_follow_message {
    const publications_record *record;
    core_str_t remote;
} pub_follow_message;

static uint32_t pub_follow_u32(size_t value) {
    uint32_t out = 0;
    if (value <= UINT32_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

static uint16_t pub_follow_u16(size_t value) {
    uint16_t out = 0;
    if (value <= UINT16_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

static bool pub_follow_delete_allowed(const ev_view *view, uint8_t channel) {
    const posting_content_state *content = pub_follow_read_content(view);
    const posting_content_channel *slot;
    if (content == NULL || channel < 1 || channel > EDITORIAL_CHANNELS_MAX) return false;
    slot = &content->channels[channel - 1u];
    if (slot->has_desc == 0 || slot->desc.mode != EDITORIAL_MODE_API) return false;
    return (slot->desc.flags & EDITORIAL_CHAN_CAN_DELETE) != 0;
}

static uint8_t pub_follow_withdraw_alert_reason(const editorial_post_withdrawn *event) {
    if (event->actor == EDITORIAL_ORIGIN_PERSON) return EDITORIAL_FOLLOW_ALERT_PERSON;
    if (event->reason == EDITORIAL_WITHDRAW_EVENT_REMOVED) return EDITORIAL_FOLLOW_ALERT_REMOVED;
    if (event->reason == EDITORIAL_WITHDRAW_EVENT_CANCELLED) return EDITORIAL_FOLLOW_ALERT_CANCELLED;
    return EDITORIAL_FOLLOW_ALERT_PERSON;
}

static bool pub_follow_delete_remote_valid(core_str_t remote) {
    return remote.len > 0 && remote.len <= EDITORIAL_PUB_FOLLOW_REMOTE_MAX && remote.ptr != NULL;
}

static bool pub_follow_emit_delete_request(ev_out *out, const publications_record *record, core_str_t remote) {
    editorial_pub_follow_op operation;
    unsigned char *tail;
    memset(&operation, 0, sizeof operation);
    memcpy(operation.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(operation.old_pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(operation.post_id, record->post_id, EDITORIAL_ID_BYTES);
    operation.revision = record->revision;
    operation.operation = EDITORIAL_FOLLOW_OP_DELETE;
    operation.channel = record->channel;
    operation.remote_id_bytes = pub_follow_u16(remote.len);
    tail = pub_follow_emit_pub_follow_op(out, &operation, pub_follow_u32(remote.len));
    if (tail == NULL) return false;
    memcpy(tail, remote.ptr, remote.len);
    ev_commit(out);
    return true;
}

static void pub_follow_emit_withdraw_alert(const ev_view *view, ev_out *out,
                                           const editorial_post_withdrawn *event,
                                           const publications_record *record) {
    const posts_state *posts = pub_follow_read_posts(view);
    const posts_entry *post = posts != NULL ? posts_find(posts, record->post_id) : NULL;
    editorial_pub_follow_alert alert;
    memset(&alert, 0, sizeof alert);
    memcpy(alert.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, record->post_id, EDITORIAL_ID_BYTES);
    if (post != NULL) memcpy(alert.event_id, post->event_id, EDITORIAL_ID_BYTES);
    alert.revision = record->revision;
    alert.channel = record->channel;
    alert.reason = pub_follow_withdraw_alert_reason(event);
    (void)pub_follow_emit_pub_follow_alert(out, &alert);
}

bool pub_follow_left_to_person(const pub_follow_action *action) {
    if (action == NULL || action->status != PUB_FOLLOW_STATUS_MANUAL) return false;
    return action->reason == EDITORIAL_FOLLOW_ALERT_PERSON || action->reason == EDITORIAL_FOLLOW_ALERT_REMOVED ||
           action->reason == EDITORIAL_FOLLOW_ALERT_CANCELLED;
}

static bool pub_follow_down_already(const pub_follow_state *follow, const publications_record *record) {
    const pub_follow_mark *mark = pub_follow_mark_for(follow, record->pub_id, record->channel);
    const pub_follow_action *action = pub_follow_action_for(follow, record->pub_id, record->channel);
    if (mark != NULL && mark->state != PUB_FOLLOW_MARK_NONE) return true;
    if (action == NULL || action->operation == CHANNELS_OP_EDIT) return false;
    return action->operation == CHANNELS_OP_DELETE || pub_follow_left_to_person(action);
}

static core_str_t pub_follow_edited_remote(const pub_follow_state *follow, const publications_record *record) {
    const pub_follow_action *action = pub_follow_action_for(follow, record->pub_id, record->channel);
    if (action == NULL || action->operation != CHANNELS_OP_EDIT) return (core_str_t){NULL, 0};
    return (core_str_t){action->remote_id, action->remote_id_bytes};
}

static void pub_follow_take_down(const ev_view *view, ev_out *out, const editorial_post_withdrawn *event,
                                 const pub_follow_message *message) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const publications_record *record = message->record;
    core_str_t remote = message->remote;
    if (pub_follow_down_already(follow, record)) return;
    if (!pub_follow_delete_remote_valid(remote)) remote = pub_follow_edited_remote(follow, record);
    if (pub_follow_delete_allowed(view, record->channel) && pub_follow_delete_remote_valid(remote)) {
        (void)pub_follow_emit_delete_request(out, record, remote);
        return;
    }
    pub_follow_emit_withdraw_alert(view, out, event, record);
}

static void pub_follow_withdraw_record(const ev_view *view, ev_out *out, const editorial_post_withdrawn *event,
                                       const publications_record *record) {
    pub_follow_message message = {.record = record};
    if (record->state != EDITORIAL_PUB_LIVE_STATE) return;
    if (memcmp(record->post_id, event->post_id, EDITORIAL_ID_BYTES) != 0) return;
    message.remote = publications_remote_id(pub_follow_read_publications(view), record);
    pub_follow_take_down(view, out, event, &message);
}

void pub_follow_on_post_withdrawn(const ev_view *view, const ev_head *head, const editorial_post_withdrawn *event,
                                  ev_out *out) {
    const publications_book *book = pub_follow_read_publications(view);
    uint32_t count;
    (void)head;
    if (book == NULL || event == NULL) return;
    count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(book, index);
        if (record != NULL) pub_follow_withdraw_record(view, out, event, record);
    }
}

static bool pub_follow_deletion_holds(const pub_follow_action *action) {
    if (action == NULL || action->operation != CHANNELS_OP_DELETE) return false;
    return action->status == PUB_FOLLOW_STATUS_PENDING || action->status == PUB_FOLLOW_STATUS_IN_FLIGHT ||
           action->status == PUB_FOLLOW_STATUS_WITHDRAWN;
}

static const pub_follow_action *pub_follow_action_before(const pub_follow_state *follow, const editorial_pub_live *event) {
    const pub_follow_action *action = pub_follow_action_for(follow, event->pub_id, event->channel);
    if (action == NULL || action->operation != CHANNELS_OP_EDIT) return NULL;
    return pub_follow_action_for(follow, action->old_pub_id, action->channel);
}

static core_str_t pub_follow_live_remote(const ev_view *view, const editorial_pub_live *event) {
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &bytes);
    if (tail == NULL || bytes < event->remote_id_bytes) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)tail, event->remote_id_bytes};
}

void pub_follow_withdraw_late(const ev_view *view, const editorial_pub_live *event, const posts_entry *post, ev_out *out) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const pub_follow_action *before = pub_follow_action_before(follow, event);
    pub_follow_message message = {.record = publications_by_id(pub_follow_read_publications(view), event->pub_id)};
    editorial_post_withdrawn withdrawn = {.revision = post->revision, .reason = post->reason, .actor = post->actor};
    if (message.record == NULL || follow == NULL) return;
    if (message.record->channel != event->channel || message.record->state == EDITORIAL_PUB_LIVE_STATE) return;
    memcpy(withdrawn.post_id, post->post_id, EDITORIAL_ID_BYTES);
    message.remote = pub_follow_live_remote(view, event);
    if (pub_follow_left_to_person(before)) {
        pub_follow_emit_withdraw_alert(view, out, &withdrawn, message.record);
    } else if (!pub_follow_deletion_holds(before)) {
        pub_follow_take_down(view, out, &withdrawn, &message);
    }
}

static void pub_follow_close_replaced(const ev_view *view, const editorial_pub_live *event, ev_out *out) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const pub_follow_action *action;
    editorial_pub_follow_closed closed;
    if (follow == NULL) return;
    action = pub_follow_action_for(follow, event->pub_id, event->channel);
    if (action == NULL || action->operation != CHANNELS_OP_EDIT) return;
    memset(&closed, 0, sizeof closed);
    memcpy(closed.pub_id, action->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, action->post_id, EDITORIAL_ID_BYTES);
    closed.channel = action->channel;
    closed.reason = EDITORIAL_FOLLOW_CLOSED_SUPERSEDED;
    (void)pub_follow_emit_pub_follow_closed(out, &closed);
}

void pub_follow_on_pub_live(const ev_view *view, const ev_head *head, const editorial_pub_live *event, ev_out *out) {
    (void)head;
    if (event == NULL) return;
    pub_follow_close_replaced(view, event, out);
    pub_follow_tell_late(view, event, out);
}

static void pub_follow_emit_failed_alert(const ev_view *view, ev_out *out, const pub_follow_action *action,
                                         const channels_ended *event) {
    const posts_state *posts = pub_follow_read_posts(view);
    const posts_entry *post = posts != NULL ? posts_find(posts, action->post_id) : NULL;
    editorial_pub_follow_alert alert;
    memset(&alert, 0, sizeof alert);
    if (action->operation == CHANNELS_OP_DELETE) memcpy(alert.pub_id, action->pub_id, EDITORIAL_ID_BYTES);
    else memcpy(alert.pub_id, action->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, action->post_id, EDITORIAL_ID_BYTES);
    if (post != NULL) memcpy(alert.event_id, post->event_id, EDITORIAL_ID_BYTES);
    alert.revision = action->revision;
    alert.channel = event->channel;
    alert.reason = EDITORIAL_FOLLOW_ALERT_FAILED;
    (void)pub_follow_emit_pub_follow_alert(out, &alert);
}

static void pub_follow_emit_ended_closed(ev_out *out, const pub_follow_action *action, const channels_ended *event) {
    editorial_pub_follow_closed closed;
    memset(&closed, 0, sizeof closed);
    memcpy(closed.pub_id, action->pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, action->post_id, EDITORIAL_ID_BYTES);
    closed.channel = event->channel;
    closed.reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN;
    (void)pub_follow_emit_pub_follow_closed(out, &closed);
}

static bool pub_follow_edit_went_with_it(const pub_follow_action *edit) {
    return edit != NULL && (edit->status == PUB_FOLLOW_STATUS_APPLIED || edit->status == PUB_FOLLOW_STATUS_UNKNOWN);
}

static void pub_follow_handle_ended(const ev_view *view, ev_out *out, const pub_follow_action *action,
                                    const channels_ended *event) {
    if (event->result == CHANNELS_RESULT_LIVE && event->operation == CHANNELS_OP_DELETE) {
        const pub_follow_action *edit = pub_follow_action_for_old(pub_follow_read_follow(view), action->pub_id, action->channel);
        pub_follow_emit_ended_closed(out, action, event);
        if (pub_follow_edit_went_with_it(edit)) pub_follow_emit_ended_closed(out, edit, event);
    } else if (event->result == CHANNELS_RESULT_CONTENT_REFUSED) {
        pub_follow_emit_failed_alert(view, out, action, event);
    }
}

static bool ended_offers_room(const channels_ended *event) {
    static const uint8_t none[EDITORIAL_ID_BYTES];
    return event->result == CHANNELS_RESULT_QUEUE_BUSY && event->call == 0u &&
           memcmp(event->pub_id, none, sizeof none) == 0;
}

static void offer_action_again(ev_out *out, const pub_follow_action *action) {
    editorial_pub_follow_op operation;
    unsigned char *tail;
    memset(&operation, 0, sizeof operation);
    memcpy(operation.pub_id, action->pub_id, EDITORIAL_ID_BYTES);
    memcpy(operation.old_pub_id, action->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(operation.post_id, action->post_id, EDITORIAL_ID_BYTES);
    operation.revision = action->revision;
    operation.operation = action->operation == CHANNELS_OP_EDIT ? EDITORIAL_FOLLOW_OP_EDIT : EDITORIAL_FOLLOW_OP_DELETE;
    operation.channel = action->channel;
    operation.remote_id_bytes = action->remote_id_bytes;
    tail = pub_follow_emit_pub_follow_op(out, &operation, action->remote_id_bytes);
    if (tail == NULL) return;
    if (action->remote_id_bytes > 0) memcpy(tail, action->remote_id, action->remote_id_bytes);
    ev_commit(out);
}

static void offer_actions_again(const pub_follow_state *follow, uint8_t channel, ev_out *out) {
    uint32_t count = pub_follow_count(follow);
    uint32_t offered = 0;
    for (uint32_t index = 0; index < count && offered < PUB_FOLLOW_OFFERS_MAX; index++) {
        const pub_follow_action *action = &follow->actions[index];
        if (action->channel != channel || action->status != PUB_FOLLOW_STATUS_PENDING) continue;
        offer_action_again(out, action);
        offered++;
    }
}

void pub_follow_on_chan_ended(const ev_view *view, const ev_head *head, const channels_ended *event, ev_out *out) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const pub_follow_action *action;
    (void)head;
    if (follow == NULL || event == NULL) return;
    if (event->operation != CHANNELS_OP_EDIT && event->operation != CHANNELS_OP_DELETE) return;
    if (ended_offers_room(event)) {
        offer_actions_again(follow, event->channel, out);
        return;
    }
    action = pub_follow_action_for(follow, event->pub_id, event->channel);
    if (action == NULL || action->operation != event->operation) return;
    pub_follow_handle_ended(view, out, action, event);
}
