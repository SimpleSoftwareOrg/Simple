#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

typedef struct posting_view_alert_cursor {
    int64_t rank;
    int64_t last_us;
    uint8_t kind;
    uint8_t subject[EDITORIAL_ID_BYTES];
    uint8_t active;
    uint8_t reserved[5];
} posting_view_alert_cursor;

static bool alert_post_present(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        if (post_id[index] != 0) return true;
    }
    return false;
}

static void order_alerts(const posting_view_facts *facts, int64_t now_utc) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        const posts_entry *entry = NULL;
        if (record->active != 0 && alert_post_present(record->post_id)) {
            entry = posts_find(facts->posts, record->post_id);
        }
        facts->order->alert_rank[slot] = posting_names_rank(facts, entry, now_utc);
    }
}

static int compare_alert(int64_t rank, const posting_alert_record *record,
                         const posting_view_alert_cursor *other) {
    if (rank != other->rank) return rank < other->rank ? -1 : 1;
    if (record->last_us != other->last_us) return record->last_us > other->last_us ? -1 : 1;
    if (record->kind != other->kind) return record->kind < other->kind ? -1 : 1;
    return memcmp(record->subject, other->subject, EDITORIAL_ID_BYTES);
}

static const posting_alert_record *next_alert(const posting_view_facts *facts,
                                              const posting_view_alert_cursor *cursor,
                                              posting_view_alert_cursor *next) {
    const posting_alert_record *best = NULL;
    memset(next, 0, sizeof *next);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        int64_t rank = facts->order->alert_rank[slot];
        if (record->active == 0) continue;
        if (cursor->active != 0 && compare_alert(rank, record, cursor) <= 0) continue;
        if (best != NULL && compare_alert(rank, record, next) >= 0) continue;
        best = record;
        *next = (posting_view_alert_cursor){.rank = rank, .last_us = record->last_us,
                                            .kind = record->kind, .active = 1u};
        memcpy(next->subject, record->subject, EDITORIAL_ID_BYTES);
    }
    return best;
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
    if (posting_alerts_advice(record->kind, record->reason) == NULL) return;
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, posting_alerts_advice(record->kind, record->reason));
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
        const posting_alert_record *record = next_alert(&ctx->facts, &cursor, &next);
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

void posting_view_render_alerts(const posting_view_ctx *ctx) {
    posting_view_pages pages = {.head = append_alerts_header, .rows = collect_alert_rows,
                                .total = posting_alerts_active(ctx->facts.alerts)};
    order_alerts(&ctx->facts, posting_view_utc(ctx->now_us));
    posting_view_render_pages(ctx, &pages);
}
