#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

typedef struct posting_view_need_cursor {
    int64_t first_us;
    uint16_t site_id;
    uint8_t reason;
    uint8_t active;
} posting_view_need_cursor;

static bool need_after(const posting_alert_record *record, const posting_view_need_cursor *cursor) {
    if (cursor->active == 0) return true;
    if (record->first_us != cursor->first_us) return record->first_us > cursor->first_us;
    if (record->site_id != cursor->site_id) return record->site_id > cursor->site_id;
    return record->reason > cursor->reason;
}

static bool need_before(const posting_alert_record *record, const posting_alert_record *best) {
    if (best == NULL) return true;
    if (record->first_us != best->first_us) return record->first_us < best->first_us;
    if (record->site_id != best->site_id) return record->site_id < best->site_id;
    return record->reason < best->reason;
}

static const posting_alert_record *next_need(const posting_alerts_state *state,
                                             const posting_view_need_cursor *cursor,
                                             posting_view_need_cursor *next) {
    const posting_alert_record *best = NULL;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || record->kind != POSTING_ALERT_DESK_STOPPED) continue;
        if (!need_after(record, cursor)) continue;
        if (need_before(record, best)) best = record;
    }
    if (best == NULL) {
        next->active = 0;
        return NULL;
    }
    next->first_us = best->first_us;
    next->site_id = best->site_id;
    next->reason = best->reason;
    next->active = 1u;
    return best;
}

static int64_t need_utc(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / 1000000;
}

static void format_need_row(posting_view_buf *buf, const posting_view_ctx *ctx,
                            const posting_alert_record *record) {
    const posts_entry *entry = posts_find(ctx->facts.posts, record->post_id);
    posting_view_buf_cstr(buf, "needs_person site=");
    posting_view_buf_u64(buf, record->site_id);
    posting_view_buf_cstr(buf, " reason=");
    posting_view_buf_cstr(buf, posting_alerts_reason_text(record->kind, record->reason));
    posting_view_buf_cstr(buf, " since_utc=");
    posting_view_buf_i64(buf, need_utc(record->first_us));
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

static size_t count_needs(const posting_alerts_state *state) {
    size_t total = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active != 0 && record->kind == POSTING_ALERT_DESK_STOPPED) total += 1u;
    }
    return total;
}

void posting_view_append_needs(const posting_view_ctx *ctx, posting_view_buf *buf) {
    posting_view_need_cursor cursor = {0};
    size_t total = count_needs(ctx->facts.alerts);
    size_t shown = 0;
    while (shown < POSTING_VIEW_INLINE_MAX) {
        posting_view_need_cursor next;
        const posting_alert_record *record = next_need(ctx->facts.alerts, &cursor, &next);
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
