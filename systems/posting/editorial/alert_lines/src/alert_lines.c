#include <string.h>

#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_renew/posting_renew.h"

bool posting_alerts_has_post(const posting_alert_record *record) {
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        if (record->post_id[index] != 0) return true;
    }
    return false;
}

void posting_alerts_put_reason(posting_view_buf *buf, const posting_alert_record *record) {
    if (record->kind == POSTING_ALERT_CHANNEL_HALTED) {
        posting_view_buf_cstr(buf, posting_halt_word(record->reason, record->http_status));
        return;
    }
    if (record->kind != POSTING_ALERT_POST_MISSED) {
        posting_view_buf_cstr(buf, posting_alerts_reason_text(record->kind, record->reason));
        return;
    }
    missed_words_why(buf, record->reason, record->limit_s);
}

void posting_alerts_put_times(posting_view_buf *buf, const posting_alert_record *record) {
    posting_view_buf_cstr(buf, " first_utc=");
    posting_view_buf_i64(buf, posting_view_utc(record->first_us));
    posting_view_buf_cstr(buf, " last_utc=");
    posting_view_buf_i64(buf, posting_view_utc(record->last_us));
    posting_view_buf_cstr(buf, " count=");
    posting_view_buf_u64(buf, record->count);
}

static posting_group group_of(const posting_alert_record *record, uint8_t arg) {
    posting_group group = {.site_id = record->site_id, .channel = record->channel, .reason = record->reason};
    memcpy(group.subject, arg == POSTING_ALERT_ARG_POST ? record->post_id : record->subject, EDITORIAL_ID_BYTES);
    return group;
}

static void put_halt_step(posting_view_buf *buf, const posting_alert_record *record) {
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_halt_step(record->reason, record->http_status));
    posting_view_buf_put_again(buf);
}

static void put_key_advice(posting_view_buf *buf, const posting_alert_record *record, posting_halt_next next) {
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_halt_step(record->reason, record->http_status));
    posting_view_buf_cstr(buf, posting_halt_next_words(next));
    if (next != POSTING_HALT_NEXT_GOES_ON || record->limit_s == 0u) return;
    posting_view_buf_cstr(buf, " and sends at once every post that is not more than ");
    posting_view_buf_length(buf, record->limit_s);
    posting_view_buf_cstr(buf, " late");
}

static void put_staff_advice(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, " do=add the key of the staff bot in the key store, or give Simple the right to read it; "
                               "then the messages go on by themselves");
}

static void put_halt_advice(posting_view_buf *buf, const posting_alert_record *record) {
    const bool names_key = record->reason == POSTING_HALT_NOT_CONFIGURED;
    put_halt_step(buf, record);
    if (record->reason == POSTING_HALT_KEY_REFUSED) {
        posting_view_buf_cstr(buf, "; if it stops on this post again, withdraw it, or change it");
    }
    posting_view_buf_put_shut(buf, names_key ? POSTING_SENDS_NAMES_KEY : POSTING_SENDS);
}

static void put_renew_advice(posting_view_buf *buf, const posting_alert_record *record) {
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_renew_step(record->reason));
    posting_view_buf_put_again(buf);
    posting_view_buf_put_shut(buf, POSTING_SENDS);
}

static void put_named_action(posting_view_buf *buf, const posting_alert_record *record) {
    posting_alert_action action = posting_alerts_action(record->kind, record->reason,
                                                         posting_alerts_has_post(record));
    const uint8_t *unread = action.arg == POSTING_ALERT_ARG_CHANNEL ? posting_view_buf_unread(buf) : NULL;
    posting_group group = group_of(record, action.arg);
    if (unread != NULL) {
        action.name = "show";
        action.arg = POSTING_ALERT_ARG_POST;
        memcpy(group.subject, unread, EDITORIAL_ID_BYTES);
    }
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, action.name);
    posting_groups_put_arg(buf, action.arg, &group);
}

void posting_alerts_put_halted_deletion(posting_view_buf *buf, const posting_alert_record *record) {
    put_named_action(buf, record);
    put_halt_step(buf, record);
    posting_view_buf_cstr(buf, "; the deletion of the message then runs by itself");
}

void posting_alerts_put_action(posting_view_buf *buf, const posting_alerts_state *state, const posting_alert_record *record) {
    const posting_halt_next next = posting_alerts_stop_next(state, record);
    put_named_action(buf, record);
    if (next != POSTING_HALT_NEXT_PERSON) put_key_advice(buf, record, next);
    else if (record->kind == POSTING_ALERT_CHANNEL_HALTED) put_halt_advice(buf, record);
    if (record->kind == POSTING_ALERT_REFRESH_FAILED) put_renew_advice(buf, record);
    if (record->kind == POSTING_ALERT_STAFF_BOT && posting_alerts_ends_by_itself(record->kind, record->reason)) {
        put_staff_advice(buf);
        return;
    }
    if (posting_alerts_advice(record->kind) == NULL) return;
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_alerts_advice(record->kind));
    posting_view_buf_put_shut(buf, posting_alerts_advice_sends(record->kind));
}

static void put_event(posting_view_buf *buf, const uint8_t *event_id) {
    if (event_id != NULL) posting_view_buf_id(buf, " event=", event_id);
}

void posting_alerts_put_place(posting_view_buf *buf, const posting_alert_record *record, const uint8_t *event_id) {
    if (record->kind == POSTING_ALERT_PUB_ATTENTION) {
        posting_view_buf_cstr(buf, " channel=");
        posting_view_buf_u64(buf, record->channel);
        put_event(buf, event_id);
        return;
    }
    if (record->kind == POSTING_ALERT_CHANNEL_HALTED && posting_alerts_has_post(record)) {
        posting_view_buf_id(buf, " post_id=", record->post_id);
    }
    if (record->kind != POSTING_ALERT_DESK_STOPPED) return;
    posting_view_buf_cstr(buf, " site=");
    posting_view_buf_u64(buf, record->site_id);
    put_event(buf, event_id);
}

enum { NEED_NUMBER_BYTES = 20 };

_Static_assert(sizeof "needs_person site= reason= since_utc= event= action=clear site_id= reason= do=\n" + 5u * NEED_NUMBER_BYTES + 2u * EDITORIAL_ID_BYTES +
                       POSTING_ALERT_STOP_REASON_BYTES + POSTING_ALERT_STOP_ACTION_BYTES <= POSTING_ALERT_NEED_BYTES,
               "the longest line about a stopped run fits the room that the header promises");

void posting_alerts_put_need(posting_view_buf *buf, const posting_alert_record *record, const uint8_t *event_id) {
    posting_view_buf_cstr(buf, "needs_person site=");
    posting_view_buf_u64(buf, record->site_id);
    posting_view_buf_cstr(buf, " reason=");
    posting_view_buf_cstr(buf, posting_alerts_reason_text(record->kind, record->reason));
    posting_view_buf_cstr(buf, " since_utc=");
    posting_view_buf_i64(buf, posting_view_utc(record->first_us));
    if (event_id != NULL) put_event(buf, event_id);
    else posting_view_buf_cstr(buf, " event=none");
    posting_view_buf_cstr(buf, " action=clear site_id=");
    posting_view_buf_u64(buf, record->site_id);
    posting_view_buf_cstr(buf, " reason=");
    posting_view_buf_u64(buf, record->reason);
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_alerts_stop_action_text(record->reason));
    posting_view_buf_raw(buf, "\n", 1u);
}
