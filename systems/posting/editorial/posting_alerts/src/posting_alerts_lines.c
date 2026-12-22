#include <string.h>

#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

bool posting_alerts_has_post(const posting_alert_record *record) {
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        if (record->post_id[index] != 0) return true;
    }
    return false;
}

static void put_length(posting_view_buf *buf, uint32_t seconds) {
    uint32_t unit = seconds % 3600u == 0 ? 3600u : seconds % 60u == 0 ? 60u : 1u;
    posting_view_buf_u64(buf, seconds / unit);
    posting_view_buf_cstr(buf, unit == 3600u ? " h" : unit == 60u ? " min" : " s");
}

void posting_alerts_put_reason(posting_view_buf *buf, const posting_alert_record *record) {
    if (record->kind != POSTING_ALERT_POST_MISSED) {
        posting_view_buf_cstr(buf, posting_alerts_reason_text(record->kind, record->reason));
        return;
    }
    if (record->reason == POSTING_ALERT_MISSED_SERVER_DOWN) {
        posting_view_buf_cstr(buf, "the server was not running; ");
    }
    posting_view_buf_cstr(buf, "it was more than ");
    put_length(buf, record->limit_s);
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

void posting_alerts_put_action(posting_view_buf *buf, const posting_alert_record *record) {
    posting_alert_action action = posting_alerts_action(record->kind, record->reason,
                                                         posting_alerts_has_post(record));
    posting_group group = group_of(record, action.arg);
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, action.name);
    posting_groups_put_arg(buf, action.arg, &group);
    if (posting_alerts_advice(record->kind, record->reason) == NULL) return;
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_alerts_advice(record->kind, record->reason));
}
