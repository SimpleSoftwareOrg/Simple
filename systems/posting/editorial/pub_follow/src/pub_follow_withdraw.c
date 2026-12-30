#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"

typedef struct pub_follow_message {
    const publications_record *record;
    core_str_t remote;
    bool is_typed;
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

static uint8_t pub_follow_withdraw_alert_reason(const editorial_post_withdrawn *event) {
    if (event->actor == EDITORIAL_ORIGIN_PERSON) return EDITORIAL_FOLLOW_ALERT_PERSON;
    if (event->reason == EDITORIAL_WITHDRAW_EVENT_REMOVED) return EDITORIAL_FOLLOW_ALERT_REMOVED;
    if (event->reason == EDITORIAL_WITHDRAW_EVENT_CANCELLED) return EDITORIAL_FOLLOW_ALERT_CANCELLED;
    return EDITORIAL_FOLLOW_ALERT_PERSON;
}

static bool pub_follow_delete_remote_valid(core_str_t remote) {
    return remote.len > 0 && remote.len <= EDITORIAL_PUB_FOLLOW_REMOTE_MAX && remote.ptr != NULL;
}

static void pub_follow_emit_delete_request(ev_out *out, const publications_record *record, core_str_t remote) {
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
    if (tail == NULL) return;
    memcpy(tail, remote.ptr, remote.len);
    ev_commit(out);
}

static void pub_follow_emit_withdraw_alert(const ev_view *view, ev_out *out,
                                           const publications_record *record, uint8_t reason) {
    const posts_state *posts = pub_follow_read_posts(view);
    const posts_entry *post = posts != NULL ? posts_find(posts, record->post_id) : NULL;
    editorial_pub_follow_alert alert;
    memset(&alert, 0, sizeof alert);
    memcpy(alert.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, record->post_id, EDITORIAL_ID_BYTES);
    if (post != NULL) memcpy(alert.event_id, post->event_id, EDITORIAL_ID_BYTES);
    alert.revision = record->revision;
    alert.channel = record->channel;
    alert.reason = reason;
    pub_follow_emit_pub_follow_alert(out, &alert);
}

static bool pub_follow_down_already(const pub_follow_state *follow, const publications_record *record) {
    const pub_follow_mark *mark = pub_follow_mark_for(follow, record->pub_id, record->channel);
    const pub_follow_action *action = pub_follow_action_for(follow, record->pub_id, record->channel);
    const bool is_landing = record->state != EDITORIAL_PUB_LIVE_STATE;
    if (is_landing && action != NULL && pub_follow_stays_after_all(follow, action)) return false;
    if (mark != NULL && mark->state != PUB_FOLLOW_MARK_NONE) return true;
    if (action == NULL || action->operation == CHANNELS_OP_EDIT) return false;
    return action->operation == CHANNELS_OP_DELETE || pub_follow_left_to_person(action);
}

static core_str_t pub_follow_edited_remote(const pub_follow_state *follow, const publications_record *record) {
    const pub_follow_action *action = pub_follow_action_for(follow, record->pub_id, record->channel);
    if (action == NULL || action->operation != CHANNELS_OP_EDIT) return (core_str_t){NULL, 0};
    return (core_str_t){action->remote_id, action->remote_id_bytes};
}

static pub_follow_hold pub_follow_hold_of(const ev_view *view, const pub_follow_message *message) {
    if (message->is_typed) return PUB_FOLLOW_HOLD_TYPED;
    return pub_follow_deletion_hold(pub_follow_read_publications(view), pub_follow_read_content(view),
                                    message->record);
}

typedef struct pub_follow_down {
    core_str_t remote;
    uint8_t alert;
} pub_follow_down;

static pub_follow_down pub_follow_down_of(const ev_view *view, const editorial_post_withdrawn *event,
                                          const pub_follow_message *message) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const publications_record *record = message->record;
    const pub_follow_hold hold = pub_follow_hold_of(view, message);
    core_str_t remote = message->remote;
    uint8_t reason = pub_follow_withdraw_alert_reason(event);
    if (pub_follow_down_already(follow, record)) return (pub_follow_down){0};
    if (!pub_follow_delete_remote_valid(remote)) remote = pub_follow_edited_remote(follow, record);
    if (pub_follow_delete_remote_valid(remote) && hold == PUB_FOLLOW_HOLD_NONE) return (pub_follow_down){.remote = remote};
    if (pub_follow_delete_remote_valid(remote) && hold == PUB_FOLLOW_HOLD_PLACE) reason = EDITORIAL_FOLLOW_ALERT_PLACE_MOVED;
    return (pub_follow_down){.alert = reason};
}

static void pub_follow_take_down(const ev_view *view, ev_out *out, const publications_record *record, const pub_follow_down *down) {
    if (down->remote.len > 0) pub_follow_emit_delete_request(out, record, down->remote);
    if (down->alert != 0u) pub_follow_emit_withdraw_alert(view, out, record, down->alert);
}

static uint8_t refused_reason(const ev_view *view, const pub_follow_action *action) {
    const bool is_known = publications_by_id(pub_follow_read_publications(view), action->old_pub_id) != NULL;
    const bool is_by_hand = posting_content_by_hand(pub_follow_read_content(view), action->channel);
    if (is_by_hand && action->operation == CHANNELS_OP_EDIT) return EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED;
    if (is_known && !pub_follow_place_holds(view, action)) return pub_follow_reason_of(action->operation, PUB_FOLLOW_HOLD_PLACE);
    if (is_known && !pub_follow_channel_can(view, action)) return pub_follow_reason_of(action->operation, PUB_FOLLOW_HOLD_CHANNEL);
    return action->operation == CHANNELS_OP_DELETE ? EDITORIAL_FOLLOW_ALERT_FAILED : EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED;
}

static bool pub_follow_tell_again(const ev_view *view, ev_out *out, const publications_record *record) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const pub_follow_action *action = pub_follow_action_for(follow, record->pub_id, record->channel);
    const bool is_given_up = pub_follow_deletion_refused(follow, record->pub_id, record->channel);
    if (!pub_follow_waits_for_a_person(follow, record->pub_id, record->channel)) return false;
    if (!is_given_up && !pub_follow_left_to_person(action)) return false;
    pub_follow_emit_withdraw_alert(view, out, record,
                                   is_given_up && !pub_follow_is_settled(action) ? refused_reason(view, action) : action->reason);
    return true;
}

static bool can_delete_by_now(const ev_view *view, const publications_record *record) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const pub_follow_action *action = pub_follow_action_for(follow, record->pub_id, record->channel);
    if (!pub_follow_withdrawal_stands(follow, record->pub_id, record->channel)) return false;
    if (action->operation != 0 || action->changed_since == 0) return false;
    return pub_follow_deletion_hold(pub_follow_read_publications(view), pub_follow_read_content(view), record) == PUB_FOLLOW_HOLD_NONE;
}

static void pub_follow_withdraw_record(const ev_view *view, ev_out *out, const editorial_post_withdrawn *event,
                                       const publications_record *record) {
    pub_follow_message message = {.record = record};
    pub_follow_down down;
    if (record->state != EDITORIAL_PUB_LIVE_STATE) return;
    if (memcmp(record->post_id, event->post_id, EDITORIAL_ID_BYTES) != 0) return;
    message.remote = publications_remote_id(pub_follow_read_publications(view), record);
    if (can_delete_by_now(view, record) && pub_follow_delete_remote_valid(message.remote)) {
        pub_follow_emit_delete_request(out, record, message.remote);
        return;
    }
    if (pub_follow_tell_again(view, out, record)) return;
    down = pub_follow_down_of(view, event, &message);
    pub_follow_take_down(view, out, record, &down);
}

void pub_follow_on_post_withdrawn(const ev_view *view, const ev_head *head, const editorial_post_withdrawn *event,
                                  ev_out *out) {
    const publications_book *book = pub_follow_read_publications(view);
    (void)head;
    if (book == NULL || event == NULL) return;
    for (uint32_t index = publications_next_of(book, event->post_id, 0u); index < PUBLICATIONS_CAP;
         index = publications_next_of(book, event->post_id, index + 1u)) {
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

bool pub_follow_withdraw_late(const ev_view *view, const editorial_pub_live *event, const editorial_post_withdrawn *withdrawn, ev_out *out) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const pub_follow_action *before = pub_follow_action_before(follow, event);
    pub_follow_message message = {.record = publications_by_id(pub_follow_read_publications(view), event->pub_id)};
    pub_follow_down down;
    if (message.record == NULL || follow == NULL) return false;
    if (message.record->channel != event->channel || message.record->state == EDITORIAL_PUB_LIVE_STATE) return false;
    message.remote = pub_follow_live_remote(view, event);
    message.is_typed = publications_typed_by(pub_follow_read_publications(view), message.record, event->actor, message.remote);
    if (pub_follow_left_to_person(before)) {
        pub_follow_emit_withdraw_alert(view, out, message.record, pub_follow_withdraw_alert_reason(withdrawn));
        return true;
    }
    if (pub_follow_deletion_holds(before)) return false;
    down = pub_follow_down_of(view, withdrawn, &message);
    pub_follow_take_down(view, out, message.record, &down);
    return down.alert != 0u;
}

static uint8_t standing_reason(const pub_follow_action *before) {
    if (pub_follow_is_withdrawn(before)) return before->withdrawn_for;
    if (before == NULL || before->status != PUB_FOLLOW_STATUS_FAILED || !pub_follow_is_settled(before)) return 0;
    return before->reason;
}

bool pub_follow_stays_withdrawn(const ev_view *view, const editorial_pub_live *event, const publications_record *record, ev_out *out) {
    const uint8_t reason = standing_reason(pub_follow_action_before(pub_follow_read_follow(view), event));
    if (reason == 0) return false;
    pub_follow_emit_withdraw_alert(view, out, record, reason);
    return true;
}

static bool pub_follow_close_replaced(const ev_view *view, const editorial_pub_live *event, ev_out *out) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const pub_follow_action *action;
    editorial_pub_follow_closed closed;
    bool is_overtaken;
    if (follow == NULL) return false;
    action = pub_follow_action_for(follow, event->pub_id, event->channel);
    if (action == NULL || action->operation != CHANNELS_OP_EDIT) return false;
    is_overtaken = pub_follow_is_overtaken(follow, action, pub_follow_live_remote(view, event));
    memset(&closed, 0, sizeof closed);
    memcpy(closed.pub_id, is_overtaken ? action->pub_id : action->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, action->post_id, EDITORIAL_ID_BYTES);
    closed.channel = action->channel;
    closed.reason = EDITORIAL_FOLLOW_CLOSED_SUPERSEDED;
    pub_follow_emit_pub_follow_closed(out, &closed);
    return is_overtaken;
}

void pub_follow_on_pub_live(const ev_view *view, const ev_head *head, const editorial_pub_live *event, ev_out *out) {
    if (event == NULL) return;
    if (pub_follow_close_replaced(view, event, out)) return;
    pub_follow_tell_late(view, head, event, out);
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
    alert.reason = refused_reason(view, action);
    if (alert.reason == EDITORIAL_FOLLOW_ALERT_FAILED && event->call == 0) alert.reason = EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE;
    pub_follow_emit_pub_follow_alert(out, &alert);
}

static void pub_follow_emit_ended_closed(ev_out *out, const pub_follow_action *action, const channels_ended *event) {
    editorial_pub_follow_closed closed;
    memset(&closed, 0, sizeof closed);
    memcpy(closed.pub_id, action->pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, action->post_id, EDITORIAL_ID_BYTES);
    closed.channel = event->channel;
    closed.reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN;
    pub_follow_emit_pub_follow_closed(out, &closed);
}

static bool pub_follow_edit_went_with_it(const pub_follow_action *edit) {
    return edit != NULL && (edit->status == PUB_FOLLOW_STATUS_APPLIED || edit->status == PUB_FOLLOW_STATUS_UNKNOWN);
}

static void pub_follow_handle_ended(const ev_view *view, ev_out *out, const pub_follow_action *action,
                                    const channels_ended *event) {
    if (pub_follow_missed_but_seen(pub_follow_read_follow(view), event)) {
        const publications_record *record = publications_by_id(pub_follow_read_publications(view), action->pub_id);
        if (record != NULL) pub_follow_emit_withdraw_alert(view, out, record, EDITORIAL_FOLLOW_ALERT_PERSON);
    } else if (event->result == CHANNELS_RESULT_LIVE && event->operation == CHANNELS_OP_DELETE) {
        const pub_follow_action *edit = pub_follow_action_for_old(pub_follow_read_follow(view), action->pub_id, action->channel);
        pub_follow_emit_ended_closed(out, action, event);
        if (pub_follow_edit_went_with_it(edit)) pub_follow_emit_ended_closed(out, edit, event);
    } else if (event->result == CHANNELS_RESULT_CONTENT_REFUSED && !pub_follow_is_settled(action)) {
        if (pub_follow_is_replaced_or_withdrawn(view, action)) return;
        pub_follow_emit_failed_alert(view, out, action, event);
    }
}

static bool ended_offers_room(const channels_ended *event) {
    static const uint8_t none[EDITORIAL_ID_BYTES];
    return event->result == CHANNELS_RESULT_QUEUE_BUSY && event->call == 0u &&
           memcmp(event->pub_id, none, sizeof none) == 0;
}

void pub_follow_on_chan_ended(const ev_view *view, const ev_head *head, const channels_ended *event, ev_out *out) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const pub_follow_action *action;
    (void)head;
    if (follow == NULL || event == NULL) return;
    if (event->operation != CHANNELS_OP_EDIT && event->operation != CHANNELS_OP_DELETE) return;
    if (ended_offers_room(event)) {
        pub_follow_offer_again(view, event->channel, out);
        return;
    }
    action = pub_follow_action_for(follow, event->pub_id, event->channel);
    if (action == NULL || action->operation != event->operation) return;
    pub_follow_handle_ended(view, out, action, event);
}
