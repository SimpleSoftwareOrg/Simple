#include <string.h>

#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_renew/posting_renew.h"

_Static_assert(POSTING_HALT_KEY_REFUSED == CHANNELS_ALERT_AUTH_EXPIRED, "a refused key is the first stop reason");
_Static_assert(POSTING_HALT_NOT_CONFIGURED == CHANNELS_ALERT_NOT_CONFIGURED, "a missing key is the second stop reason");
_Static_assert(POSTING_HALT_REPEATED_FAILURE == CHANNELS_ALERT_REPEATED_FAILURE, "repeated failure is the third stop reason");
_Static_assert(POSTING_ALERT_CHANNEL_UNKNOWN_GAVE_UP == CHANNELS_ALERT_UNKNOWN_GAVE_UP, "the words know the lost answer by its number");
_Static_assert(POSTING_ALERT_CHANNEL_POST_GONE == CHANNELS_ALERT_POST_GONE, "the words know the missing post by its number");
_Static_assert(POSTING_ALERT_CHANNEL_REJECTED_AFTER == CHANNELS_ALERT_REJECTED_AFTER, "the words know the late refusal by its number");
_Static_assert(POSTING_ALERT_DESK_STOP_MAX == ASSIST_STOP_IO, "the words cover every reason of a stopped desk run");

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
    if (record->reason == POSTING_ALERT_MISSED_SERVER_DOWN) {
        posting_view_buf_cstr(buf, "the server was not running; ");
    }
    posting_view_buf_cstr(buf, "it was more than ");
    posting_view_buf_length(buf, record->limit_s);
    posting_view_buf_cstr(buf, " late");
}

void posting_alerts_put_week(posting_view_buf *buf, const posting_alert_record *record) {
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    if (record->kind != POSTING_ALERT_WEEK_BATCH_INCOMPLETE) return;
    posting_view_buf_cstr(buf, " week=");
    if (!rules_ymd_from_day(record->week_day, &year, &month, &day)) {
        posting_view_buf_cstr(buf, "unknown");
    } else {
        posting_view_buf_day(buf, year, month, day);
    }
    posting_view_buf_cstr(buf, " left_out=");
    posting_view_buf_u64(buf, record->left_out);
    posting_view_buf_cstr(buf, " total=");
    posting_view_buf_u64(buf, record->total);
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

static void put_halt_advice(posting_view_buf *buf, const posting_alert_record *record) {
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_halt_step(record->reason, record->http_status));
    posting_view_buf_cstr(buf, ", then switch the channel on again");
    if (record->reason != POSTING_HALT_KEY_REFUSED) return;
    posting_view_buf_cstr(buf, "; if it stops on this post again, withdraw it, or change it");
}

static void put_renew_advice(posting_view_buf *buf, const posting_alert_record *record) {
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_renew_step(record->reason));
    posting_view_buf_cstr(buf, ", then switch the channel on again");
}

void posting_alerts_put_action(posting_view_buf *buf, const posting_alert_record *record) {
    posting_alert_action action = posting_alerts_action(record->kind, record->reason,
                                                         posting_alerts_has_post(record));
    posting_group group = group_of(record, action.arg);
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, action.name);
    posting_groups_put_arg(buf, action.arg, &group);
    if (record->kind == POSTING_ALERT_CHANNEL_HALTED) put_halt_advice(buf, record);
    if (record->kind == POSTING_ALERT_REFRESH_FAILED) put_renew_advice(buf, record);
    if (posting_alerts_advice(record->kind) == NULL) return;
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_alerts_advice(record->kind));
}
