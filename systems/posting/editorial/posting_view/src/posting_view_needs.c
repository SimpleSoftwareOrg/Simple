#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static void format_need_row(posting_view_buf *buf, const posting_view_ctx *ctx,
                            const posting_alert_record *record) {
    const posts_entry *entry = posts_find(ctx->facts.posts, record->post_id);
    posting_view_buf_cstr(buf, "needs_person site=");
    posting_view_buf_u64(buf, record->site_id);
    posting_view_buf_cstr(buf, " reason=");
    posting_view_buf_cstr(buf, posting_alerts_reason_text(record->kind, record->reason));
    posting_view_buf_cstr(buf, " since_utc=");
    posting_view_buf_i64(buf, posting_view_utc(record->first_us));
    posting_view_buf_cstr(buf, " event=");
    if (entry != NULL) posting_view_buf_hex(buf, entry->event_id, EDITORIAL_ID_BYTES);
    else posting_view_buf_cstr(buf, "none");
    posting_view_buf_cstr(buf, " action=clear site_id=");
    posting_view_buf_u64(buf, record->site_id);
    posting_view_buf_cstr(buf, " reason=");
    posting_view_buf_u64(buf, record->reason);
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_alerts_stop_action_text(record->reason));
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_view_append_needs(const posting_view_ctx *ctx, posting_view_buf *buf) {
    posting_alerts_need_cursor cursor = {0};
    size_t total = posting_alerts_needs(ctx->facts.alerts);
    size_t shown = 0;
    while (shown < POSTING_VIEW_INLINE_MAX) {
        posting_alerts_need_cursor next;
        const posting_alert_record *record = posting_alerts_next_need(ctx->facts.alerts, &cursor, &next);
        if (record == NULL) break;
        format_need_row(buf, ctx, record);
        if (buf->overflow) return;
        cursor = next;
        shown += 1u;
    }
    if (total > shown) {
        posting_view_buf_cstr(buf, "needs_person_more=");
        posting_view_buf_u64(buf, total - shown);
        posting_view_buf_raw(buf, "\n", 1u);
    }
}
