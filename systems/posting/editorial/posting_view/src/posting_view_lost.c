#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

_Static_assert((uint32_t)POSTING_PLANS_CAP >= (uint32_t)POSTS_CAP, "every post has room for its plan");

static void put_why(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *lost) {
    const posting_plan *held = posting_plans_lost(&facts->alerts->plans, lost->post_id);
    lost_words_plan plan = {.content = facts->content, .post_id = lost->post_id, .stale_reason = lost->reason};
    if (held != NULL) plan.approved_start_utc = held->approved_start_utc;
    lost_words_why(buf, &plan);
}

static void put_failed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *failed) {
    const posting_plan *plan = posting_plans_of(&facts->alerts->plans, failed->post_id);
    const publications_record *rec = plan == NULL ? NULL : publications_by_id(facts->pubs, plan->pub_id);
    if (rec == NULL) posting_alerts_put_reason(buf, failed);
    else posting_view_put_failed_why(buf, facts, rec);
}

static void put_event_changed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const posting_content_event *event = entry == NULL ? NULL : posting_lines_event(facts->content, entry->event_id);
    posting_alerts_put_reason(buf, record);
    if (event != NULL && event->has_core != 0 && record->due_utc > 0 && event->start_utc != record->due_utc) {
        (void)posting_names_append_time(buf, facts, record->due_utc, ": its start, from ");
        (void)posting_names_append_time(buf, facts, event->start_utc, " to ");
    }
    posting_view_buf_cstr(buf, "; the old text is still online");
}

static live_words_case live_case_of(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const posting_content_channel *channel = NULL;
    live_words_case item = {.reason = record->reason, .post_state = entry != NULL ? entry->state : 0u};
    if (record->channel >= 1u && record->channel <= POSTING_CONTENT_CHANNELS_CAP) channel = &facts->content->channels[record->channel - 1u];
    if (channel == NULL || channel->has_desc == 0 || channel->desc.mode != EDITORIAL_MODE_API) return item;
    item.can_edit = (channel->desc.flags & EDITORIAL_CHAN_CAN_EDIT) != 0 ? 1u : 0u;
    item.can_delete = (channel->desc.flags & EDITORIAL_CHAN_CAN_DELETE) != 0 ? 1u : 0u;
    return item;
}

static void put_live_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const live_words_case item = live_case_of(facts, record);
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, live_words_action(&item));
    posting_view_buf_id(buf, " post_id=", record->post_id);
    posting_view_buf_cstr(buf, " do=");
    live_words_do(buf, &item);
}

void posting_view_put_alert_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->kind == POSTING_ALERT_APPROVAL_LOST) put_why(buf, facts, record);
    else if (record->kind == POSTING_ALERT_POST_FAILED) put_failed(buf, facts, record);
    else if (live_words_covers(record->kind, record->reason) && record->reason == POSTING_ALERT_REASON_EVENT) put_event_changed(buf, facts, record);
    else posting_alerts_put_reason(buf, record);
}

void posting_view_put_alert_planned(posting_view_buf *buf, const posting_view_ctx *ctx, const posting_alert_record *record) {
    bool lost = record->kind == POSTING_ALERT_APPROVAL_LOST;
    if (!lost && record->kind != POSTING_ALERT_POST_MISSED && record->kind != POSTING_ALERT_POST_FAILED) return;
    (void)posting_names_append_time(buf, &ctx->facts, record->due_utc, " planned=");
    if (lost && posting_view_utc(ctx->now_us) >= record->due_utc) posting_view_buf_cstr(buf, ", the time has passed");
}

void posting_view_put_alert_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    bool failed = record->kind == POSTING_ALERT_POST_FAILED;
    lost_words_step step;
    if (live_words_covers(record->kind, record->reason) && posting_alerts_has_post(record)) {
        put_live_action(buf, facts, record);
        return;
    }
    if ((record->kind != POSTING_ALERT_APPROVAL_LOST && !failed) || entry == NULL) {
        posting_alerts_put_action(buf, record);
        return;
    }
    step = failed ? failed_words_next(facts->content, entry->post_id, entry->state)
                  : lost_words_next(facts->content, entry->post_id, entry->state);
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, step.action);
    posting_view_buf_id(buf, " post_id=", record->post_id);
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, step.todo);
}

void posting_view_put_lost_plan(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *record = facts->alerts == NULL ? NULL : posting_alerts_lost_of(facts->alerts, entry->post_id);
    bool lost = record != NULL;
    if (!lost && facts->alerts != NULL) record = posting_alerts_failed_of(facts->alerts, entry->post_id);
    if (record == NULL) return;
    posting_view_buf_cstr(buf, lost ? "plan lost" : "not sent");
    (void)posting_names_append_time(buf, facts, record->due_utc, ", it was planned for ");
    posting_view_buf_cstr(buf, ": ");
    posting_view_put_alert_reason(buf, facts, record);
    if (!lost) {
        posting_view_buf_cstr(buf, "\ndo: ");
        posting_view_buf_cstr(buf, failed_words_next(facts->content, entry->post_id, entry->state).todo);
    }
    posting_view_buf_raw(buf, "\n", 1u);
}
