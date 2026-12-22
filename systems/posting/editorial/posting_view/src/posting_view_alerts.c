#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

typedef struct posting_view_alert_cursor {
    int64_t last_us;
    uint8_t kind;
    uint8_t subject[EDITORIAL_ID_BYTES];
    uint8_t active;
    uint8_t reserved[5];
} posting_view_alert_cursor;

static bool alert_after_cursor(const posting_alert_record *record, const posting_view_alert_cursor *cursor) {
    if (cursor->active == 0) return true;
    if (record->last_us != cursor->last_us) return record->last_us < cursor->last_us;
    if (record->kind != cursor->kind) return record->kind > cursor->kind;
    return memcmp(record->subject, cursor->subject, EDITORIAL_ID_BYTES) > 0;
}

static bool alert_before_best(const posting_alert_record *record, const posting_alert_record *best) {
    if (best == NULL) return true;
    if (record->last_us != best->last_us) return record->last_us > best->last_us;
    if (record->kind != best->kind) return record->kind < best->kind;
    return memcmp(record->subject, best->subject, EDITORIAL_ID_BYTES) < 0;
}

static const posting_alert_record *next_alert(const posting_alerts_state *state,
                                              const posting_view_alert_cursor *cursor,
                                              posting_view_alert_cursor *next) {
    const posting_alert_record *best = NULL;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || !alert_after_cursor(record, cursor)) continue;
        if (alert_before_best(record, best)) best = record;
    }
    if (best == NULL) {
        next->active = 0;
        return NULL;
    }
    next->last_us = best->last_us;
    next->kind = best->kind;
    memcpy(next->subject, best->subject, EDITORIAL_ID_BYTES);
    next->active = 1u;
    return best;
}

static bool alert_post_present(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        if (post_id[index] != 0) return true;
    }
    return false;
}

static void format_alert_event(posting_view_buf *buf, const posting_view_ctx *ctx,
                               const posting_alert_record *record) {
    const posts_entry *entry = posts_find(ctx->facts.posts, record->post_id);
    if (entry == NULL) return;
    posting_view_buf_id(buf, " event=", entry->event_id);
}

static void format_alert_place(posting_view_buf *buf, const posting_view_ctx *ctx,
                               const posting_alert_record *record) {
    if (record->kind == POSTING_ALERT_PUB_ATTENTION) {
        posting_view_buf_cstr(buf, " channel=");
        posting_view_buf_u64(buf, record->channel);
        format_alert_event(buf, ctx, record);
        return;
    }
    if (record->kind != POSTING_ALERT_DESK_STOPPED) return;
    posting_view_buf_cstr(buf, " site=");
    posting_view_buf_u64(buf, record->site_id);
    format_alert_event(buf, ctx, record);
}

static void format_alert_identity(posting_view_buf *buf, const posting_view_ctx *ctx,
                                  const posting_alert_record *record) {
    posting_view_buf_cstr(buf, "alert kind=");
    posting_view_buf_cstr(buf, posting_alerts_kind_name(record->kind));
    posting_view_buf_id(buf, " subject=", record->subject);
    format_alert_place(buf, ctx, record);
    posting_view_buf_cstr(buf, " severity=");
    posting_view_buf_cstr(buf, record->severity == POSTING_ALERT_SEVERITY_INFO ? "info" : "person");
    posting_view_buf_cstr(buf, " reason=");
    posting_view_buf_cstr(buf, posting_alerts_reason_text(record->kind, record->reason));
}

static void format_alert_times(posting_view_buf *buf, const posting_alert_record *record) {
    posting_view_buf_cstr(buf, " first_utc=");
    posting_view_buf_i64(buf, posting_view_utc(record->first_us));
    posting_view_buf_cstr(buf, " last_utc=");
    posting_view_buf_i64(buf, posting_view_utc(record->last_us));
    posting_view_buf_cstr(buf, " count=");
    posting_view_buf_u64(buf, record->count);
}

static void format_alert_action_arg(posting_view_buf *buf, const posting_alert_record *record, uint8_t arg) {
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

static void format_alert_action(posting_view_buf *buf, const posting_alert_record *record) {
    posting_alert_action action = posting_alerts_action(record->kind, record->reason,
                                                         alert_post_present(record->post_id));
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, action.name);
    format_alert_action_arg(buf, record, action.arg);
}

static void format_alert_week(posting_view_buf *buf, const posting_alert_record *record) {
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

static void format_alert_names(posting_view_buf *buf, const posting_view_ctx *ctx,
                               const posting_alert_record *record) {
    posting_alert_action action = posting_alerts_action(record->kind, record->reason,
                                                         alert_post_present(record->post_id));
    bool numbered = record->kind == POSTING_ALERT_PUB_ATTENTION || action.arg == POSTING_ALERT_ARG_CHANNEL;
    if (!alert_post_present(record->post_id)) return;
    posting_names_append_tail(buf, &ctx->facts, posts_find(ctx->facts.posts, record->post_id),
                                  numbered ? " channel_name=" : " channel=");
}

static void format_alert_row(posting_view_buf *buf, const posting_view_ctx *ctx,
                             const posting_alert_record *record) {
    format_alert_identity(buf, ctx, record);
    format_alert_week(buf, record);
    format_alert_times(buf, record);
    format_alert_action(buf, record);
    format_alert_names(buf, ctx, record);
    posting_view_buf_raw(buf, "\n", 1u);
}

static bool append_whole_alert_row(posting_view_buf *buf, const posting_view_ctx *ctx,
                                   const posting_alert_record *record) {
    size_t mark = buf->used;
    format_alert_row(buf, ctx, record);
    if (!buf->overflow) return true;
    buf->used = mark;
    return false;
}

static size_t collect_alert_rows(const posting_view_ctx *ctx, size_t offset, size_t cap,
                                 posting_view_buf *buf) {
    posting_view_alert_cursor cursor = {0};
    size_t step = 0;
    size_t emitted = 0;
    while (emitted < cap) {
        posting_view_alert_cursor next;
        const posting_alert_record *record = next_alert(ctx->facts.alerts, &cursor, &next);
        if (record == NULL) break;
        if (step >= offset) {
            if (!append_whole_alert_row(buf, ctx, record)) return emitted;
            emitted += 1u;
        }
        cursor = next;
        step += 1u;
    }
    return emitted;
}

static void append_alerts_header(posting_view_buf *buf, const posting_view_ctx *ctx, size_t total) {
    posting_view_buf_cstr(buf, "alerts: ");
    posting_view_buf_u64(buf, total);
    posting_view_buf_cstr(buf, " dropped=");
    posting_view_buf_u64(buf, posting_alerts_dropped(ctx->facts.alerts));
    posting_view_buf_raw(buf, "\n", 1u);
}

static void append_alerts_fitting(const posting_view_ctx *ctx, size_t total, size_t offset,
                                  posting_view_buf *reply) {
    size_t shown;
    reply->cap = POSTING_VIEW_REPLY_MAX - POSTING_VIEW_MORE_ROOM;
    shown = collect_alert_rows(ctx, offset, POSTING_VIEW_INLINE_MAX, reply);
    reply->cap = POSTING_VIEW_REPLY_MAX;
    reply->overflow = false;
    posting_view_put_more(reply, total - offset - shown, offset + shown);
}

static void send_alerts_blob(const posting_view_ctx *ctx, size_t total, size_t offset, bool with_rows) {
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_VIEW_LIST_CAP};
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    size_t emitted = collect_alert_rows(ctx, offset, POSTING_VIEW_BLOB_ROWS_MAX, &list);
    uint32_t list_len = 0;
    if (!posting_view_narrow_u32(list.used, &list_len)) return;
    (void)posting_view_emit_blob(ctx, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash);
    append_alerts_header(&reply, ctx, total);
    posting_view_put_blob_ref(&reply, "list_blob", ctx->scratch->blob_hash, list_len);
    if (offset + emitted < total) posting_view_buf_cstr(&reply, " truncated=1");
    posting_view_buf_raw(&reply, "\n", 1u);
    if (with_rows) append_alerts_fitting(ctx, total, offset, &reply);
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}

static void send_alerts_inline(const posting_view_ctx *ctx, size_t total, size_t offset, size_t limit) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    append_alerts_header(&reply, ctx, total);
    if (offset < total) (void)collect_alert_rows(ctx, offset, limit, &reply);
    if (reply.overflow) {
        send_alerts_blob(ctx, total, offset, true);
        return;
    }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}

void posting_view_render_alerts(const posting_view_ctx *ctx) {
    size_t total = posting_alerts_active(ctx->facts.alerts);
    size_t offset = ctx->answer->revision;
    size_t limit = ctx->answer->count;
    if (limit == 0 || limit > POSTING_VIEW_INLINE_MAX) limit = POSTING_VIEW_INLINE_MAX;
    if (total > limit && offset < total) {
        send_alerts_blob(ctx, total, offset, false);
        return;
    }
    send_alerts_inline(ctx, total, offset, limit);
}
