#include <string.h>

#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/notices/notice_words.h"

static const char *const LEADS[POSTING_ALERT_MAX + 1] = {
    [POSTING_ALERT_DRAFT_WAIT] = "waiting for approval",
    [POSTING_ALERT_PUB_WAIT] = "waiting for a person, ",
    [POSTING_ALERT_CHANNEL_HALTED] = "the channel is stopped, ",
    [POSTING_ALERT_REFRESH_FAILED] = "the channel is stopped, ",
    [POSTING_ALERT_POST_GONE] = "the post is no longer online",
    [POSTING_ALERT_REJECTED_AFTER] = "the channel rejected the post after it had taken it",
    [POSTING_ALERT_MANUAL_PACK] = "ready to be posted by hand",
    [POSTING_ALERT_POST_MISSED] = "not sent, ",
    [POSTING_ALERT_APPROVAL_LOST] = "the approval was lost, ",
    [POSTING_ALERT_POST_FAILED] = "not sent, ",
    [POSTING_ALERT_STAFF_BOT] = "for an owner, ",
};

static bool has_address(const posting_view_buf *buf, size_t mark) {
    static const char SIGN[] = "://";
    const size_t len = sizeof SIGN - 1u;
    for (size_t place = mark; place + len <= buf->used; place++) {
        if (memcmp(buf->data + place, SIGN, len) == 0) return true;
    }
    return false;
}

static void put_lost(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    static const uint8_t NO_POST[EDITORIAL_ID_BYTES];
    const posting_plan *held = posting_plans_lost(&facts->alerts->plans, record->post_id);
    lost_words_plan plan = {.content = facts->content, .post_id = record->post_id, .stale_reason = record->reason};
    size_t mark = buf->used;
    if (held != NULL) plan.approved_start_utc = held->approved_start_utc;
    lost_words_why(buf, &plan);
    if (!has_address(buf, mark)) return;
    buf->used = mark;
    plan.post_id = NO_POST;
    lost_words_why(buf, &plan);
}

static void put_failed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posting_plan *plan = posting_plans_of(&facts->alerts->plans, record->post_id);
    const publications_record *pub = plan == NULL ? NULL : publications_by_id(facts->pubs, plan->pub_id);
    failed_words_case item = {0};
    if (pub != NULL) {
        item.http_status = pub->http_status;
        item.actor = pub->actor;
        item.held_why = posting_content_held_why(facts->content, pub->pub_id);
    }
    failed_words_why(buf, &item);
}

static void put_week(posting_view_buf *buf, const posting_alert_record *record) {
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    posting_view_buf_cstr(buf, "the week");
    if (rules_ymd_from_day(record->week_day, &year, &month, &day)) {
        posting_view_buf_cstr(buf, " from ");
        posting_view_buf_day(buf, year, month, day);
    }
    posting_view_buf_cstr(buf, " was released without ");
    posting_view_buf_u64(buf, record->left_out);
    posting_view_buf_cstr(buf, " of ");
    posting_view_buf_u64(buf, record->total);
    posting_view_buf_cstr(buf, " posts");
}

static void put_desk(posting_view_buf *buf, const posting_alert_record *record) {
    posting_view_buf_cstr(buf, "the desk run for site ");
    posting_view_buf_u64(buf, record->site_id);
    posting_view_buf_cstr(buf, " stopped, ");
    posting_alerts_put_reason(buf, record);
}

static bool lead_says_all(uint8_t kind) {
    return kind == POSTING_ALERT_DRAFT_WAIT || kind == POSTING_ALERT_POST_GONE || kind == POSTING_ALERT_REJECTED_AFTER ||
           kind == POSTING_ALERT_MANUAL_PACK;
}

void notice_words_put_planned(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    bool planned = record->kind == POSTING_ALERT_APPROVAL_LOST || record->kind == POSTING_ALERT_POST_MISSED ||
                   record->kind == POSTING_ALERT_POST_FAILED;
    if (!planned || record->due_utc <= 0) return;
    posting_view_buf_cstr(buf, ", planned for ");
    notice_words_put_time(buf, facts, record->due_utc);
}

static void cut_fields(posting_view_buf *buf, size_t mark) {
    size_t gap = mark;
    for (size_t place = mark; place < buf->used; place++) {
        if (buf->data[place] == ' ') gap = place;
        if (buf->data[place] != '=') continue;
        buf->used = gap;
        return;
    }
}

static void put_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    posting_alert_record plain = *record;
    plain.total = 0;
    posting_view_put_alert_reason(buf, facts, &plain);
}

static bool is_lost_number(const posting_view_facts *facts, const posting_alert_record *record) {
    return record->kind == POSTING_ALERT_POST_GONE && posting_facts_typed_number(facts, record->subject).len > 0u;
}

static void put_by_kind(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    size_t mark = buf->used;
    if (is_lost_number(facts, record)) {
        put_reason(buf, facts, record);
        return;
    }
    if (record->kind <= POSTING_ALERT_MAX) posting_view_buf_cstr(buf, LEADS[record->kind]);
    if (lead_says_all(record->kind)) return;
    if (record->kind == POSTING_ALERT_APPROVAL_LOST) put_lost(buf, facts, record);
    else if (record->kind == POSTING_ALERT_POST_FAILED) put_failed(buf, facts, record);
    else put_reason(buf, facts, record);
    cut_fields(buf, mark);
}

void notice_words_put_what(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (posting_alerts_not_sent(record)) notice_words_put_not_sent(buf, facts, record);
    else if (record->kind == POSTING_ALERT_WEEK_BATCH_INCOMPLETE) put_week(buf, record);
    else if (record->kind == POSTING_ALERT_DESK_STOPPED) put_desk(buf, record);
    else put_by_kind(buf, facts, record);
}
