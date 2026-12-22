#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

_Static_assert((uint32_t)POSTING_PLANS_CAP >= (uint32_t)POSTS_CAP, "every post has room for its plan");

static void put_why(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *lost) {
    const posting_plan *held = posting_plans_lost(&facts->alerts->plans, lost->post_id);
    lost_words_plan plan = {.content = facts->content, .post_id = lost->post_id, .stale_reason = lost->reason};
    if (held != NULL) plan.approved_start_utc = held->approved_start_utc;
    lost_words_why(buf, &plan);
}

void posting_view_put_alert_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->kind == POSTING_ALERT_APPROVAL_LOST) put_why(buf, facts, record);
    else posting_alerts_put_reason(buf, record);
}

void posting_view_put_alert_planned(posting_view_buf *buf, const posting_view_ctx *ctx, const posting_alert_record *record) {
    bool lost = record->kind == POSTING_ALERT_APPROVAL_LOST;
    if (!lost && record->kind != POSTING_ALERT_POST_MISSED) return;
    (void)posting_names_append_time(buf, &ctx->facts, record->due_utc, " planned=");
    if (lost && posting_view_utc(ctx->now_us) >= record->due_utc) posting_view_buf_cstr(buf, ", the time has passed");
}

void posting_view_put_alert_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    if (record->kind != POSTING_ALERT_APPROVAL_LOST || entry == NULL) {
        posting_alerts_put_action(buf, record);
        return;
    }
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, lost_words_action(entry->state));
    posting_view_buf_id(buf, " post_id=", record->post_id);
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, lost_words_do(entry->state));
}

void posting_view_put_lost_plan(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *lost = facts->alerts == NULL ? NULL : posting_alerts_lost_of(facts->alerts, entry->post_id);
    if (lost == NULL) return;
    posting_view_buf_cstr(buf, "plan lost");
    (void)posting_names_append_time(buf, facts, lost->due_utc, ", it was planned for ");
    posting_view_buf_cstr(buf, ": ");
    put_why(buf, facts, lost);
    posting_view_buf_raw(buf, "\n", 1u);
}
