#include <string.h>

#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

enum { WEEK_POSTS_MAX = 2048 };

static bool week_batch_released_valid(const ev_head *head, const editorial_week_batch_released *event) {
    if (head->len != sizeof *event) return false;
    if (event->channel == 0u || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->week_day < 0 || event->week_day > EDITORIAL_RULE_DAY_MAX) return false;
    if (event->total < 1u || event->total > WEEK_POSTS_MAX || event->left_out > event->total) return false;
    return posting_alerts_zero(event->reserved, sizeof event->reserved);
}

void posting_alerts_list_on_week_batch_released(posting_alerts_state *state, const ev_head *head,
                                               const editorial_week_batch_released *event) {
    uint8_t subject[EDITORIAL_ID_BYTES] = {0};
    posting_alert_raise_req req;
    uint32_t day = 0u;
    if (!week_batch_released_valid(head, event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    if (event->left_out == 0u) return;
    memcpy(&day, &event->week_day, sizeof day);
    memcpy(subject, &day, sizeof day);
    subject[sizeof day] = event->channel;
    req = (posting_alert_raise_req){.subject = subject, .post_id = NULL, .time_us = head->time_us,
                                    .week_day = event->week_day, .left_out = event->left_out, .total = event->total,
                                    .kind = POSTING_ALERT_WEEK_BATCH_INCOMPLETE, .channel = event->channel,
                                    .reason = 1u};
    posting_alerts_raise(state, &req);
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
