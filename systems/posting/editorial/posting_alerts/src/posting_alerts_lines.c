#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

bool posting_alerts_has_post(const posting_alert_record *record) {
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        if (record->post_id[index] != 0) return true;
    }
    return false;
}

void posting_alerts_put_times(posting_view_buf *buf, const posting_alert_record *record) {
    posting_view_buf_cstr(buf, " first_utc=");
    posting_view_buf_i64(buf, posting_view_utc(record->first_us));
    posting_view_buf_cstr(buf, " last_utc=");
    posting_view_buf_i64(buf, posting_view_utc(record->last_us));
    posting_view_buf_cstr(buf, " count=");
    posting_view_buf_u64(buf, record->count);
}

static void put_action_arg(posting_view_buf *buf, const posting_alert_record *record, uint8_t arg) {
    if (arg == POSTING_ALERT_ARG_POST) {
        posting_view_buf_id(buf, " post_id=", record->post_id);
    } else if (arg == POSTING_ALERT_ARG_PUB) {
        posting_view_buf_id(buf, " pub_id=", record->subject);
    } else if (arg == POSTING_ALERT_ARG_CHANNEL) {
        posting_view_buf_cstr(buf, " channel=");
        posting_view_buf_u64(buf, record->channel);
    } else if (arg == POSTING_ALERT_ARG_JOB) {
        posting_view_buf_id(buf, " job_id=", record->subject);
    } else if (arg == POSTING_ALERT_ARG_SITE) {
        posting_view_buf_cstr(buf, " site_id=");
        posting_view_buf_u64(buf, record->site_id);
        posting_view_buf_cstr(buf, " reason=");
        posting_view_buf_u64(buf, record->reason);
    }
}

void posting_alerts_put_action(posting_view_buf *buf, const posting_alert_record *record) {
    posting_alert_action action = posting_alerts_action(record->kind, record->reason,
                                                         posting_alerts_has_post(record));
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, action.name);
    put_action_arg(buf, record, action.arg);
    if (posting_alerts_advice(record->kind, record->reason) == NULL) return;
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_alerts_advice(record->kind, record->reason));
}
