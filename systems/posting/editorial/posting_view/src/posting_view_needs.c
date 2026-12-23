#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

void posting_view_append_needs(const posting_view_ctx *ctx, posting_view_buf *buf) {
    posting_alerts_need_cursor cursor = {0};
    size_t total = posting_alerts_needs(ctx->facts.alerts);
    size_t shown = 0;
    while (shown < POSTING_VIEW_INLINE_MAX) {
        posting_alerts_need_cursor next;
        const posting_alert_record *record = posting_alerts_next_need(ctx->facts.alerts, &cursor, &next);
        if (record == NULL) break;
        posting_alerts_put_need(buf, record, posting_view_event_of(&ctx->facts, record));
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
