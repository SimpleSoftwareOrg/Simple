#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

typedef struct posting_view_alert_cursor {
    int64_t rank;
    int64_t last_us;
    uint8_t kind;
    uint8_t subject[EDITORIAL_ID_BYTES];
    uint8_t active;
    uint8_t reserved[5];
} posting_view_alert_cursor;

static size_t order_alerts(const posting_view_facts *facts, int64_t now_utc) {
    size_t shown = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        const posts_entry *entry = NULL;
        facts->order->alert_rank[slot] = POSTING_VIEW_RANK_HIDDEN;
        if (!posting_rows_alert_shown(facts, record)) continue;
        shown += 1u;
        if (posting_alerts_has_post(record)) entry = posts_find(facts->posts, record->post_id);
        facts->order->alert_rank[slot] = posting_names_rank(facts, entry, now_utc);
    }
    return shown;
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
        if (rank == POSTING_VIEW_RANK_HIDDEN) continue;
        if (cursor->active != 0 && compare_alert(rank, record, cursor) <= 0) continue;
        if (best != NULL && compare_alert(rank, record, next) >= 0) continue;
        best = record;
        *next = (posting_view_alert_cursor){.rank = rank, .last_us = record->last_us,
                                            .kind = record->kind, .active = 1u};
        memcpy(next->subject, record->subject, EDITORIAL_ID_BYTES);
    }
    return best;
}

static void posting_view_put_alert_planned(posting_view_buf *buf, const posting_view_ctx *ctx, const posting_alert_record *record) {
    bool lost = record->kind == POSTING_ALERT_APPROVAL_LOST;
    if (!lost && record->kind != POSTING_ALERT_POST_MISSED && record->kind != POSTING_ALERT_POST_FAILED) return;
    (void)posting_names_append_time(buf, &ctx->facts, record->due_utc, " planned=");
    if (lost && posting_view_utc(ctx->now_us) >= record->due_utc) posting_view_buf_cstr(buf, ", the time has passed");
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
    if (record->kind == POSTING_ALERT_CHANNEL_HALTED && posting_alerts_has_post(record)) {
        posting_view_buf_id(buf, " post_id=", record->post_id);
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
    posting_view_put_alert_reason(buf, &ctx->facts, record);
}

static void format_alert_names(posting_view_buf *buf, const posting_view_ctx *ctx,
                               const posting_alert_record *record) {
    posting_alert_action action = posting_alerts_action(record->kind, record->reason,
                                                         posting_alerts_has_post(record));
    bool numbered = record->kind == POSTING_ALERT_PUB_ATTENTION || action.arg == POSTING_ALERT_ARG_CHANNEL;
    if (!posting_alerts_has_post(record)) return;
    posting_names_append_tail(buf, &ctx->facts, posts_find(ctx->facts.posts, record->post_id),
                                  numbered ? " channel_name=" : " channel=");
}

static void format_alert_address(posting_view_buf *buf, const posting_view_ctx *ctx,
                                 const posting_alert_record *record) {
    core_str_t address;
    if (record->kind != POSTING_ALERT_PUB_ATTENTION) return;
    address = publications_url(ctx->facts.pubs, publications_by_id(ctx->facts.pubs, record->subject));
    if (address.len == 0 || address.ptr == NULL) return;
    posting_view_buf_cstr(buf, " address=");
    posting_view_buf_plain(buf, address.ptr, address.len);
}

static void format_alert_row(posting_view_buf *buf, const posting_view_ctx *ctx,
                             const posting_alert_record *record) {
    if (posting_rows_put_not_sent(buf, &ctx->facts, record)) return;
    format_alert_identity(buf, ctx, record);
    posting_alerts_put_week(buf, record);
    posting_view_put_alert_planned(buf, ctx, record);
    posting_alerts_put_times(buf, record);
    posting_view_put_alert_action(buf, &ctx->facts, record);
    format_alert_address(buf, ctx, record);
    format_alert_names(buf, ctx, record);
    if (record->kind == POSTING_ALERT_PUB_ATTENTION) approval_words_moved_button(buf, ctx->facts.content, record->post_id);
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
    posting_view_pages pages = {.head = append_alerts_header, .rows = collect_alert_rows};
    pages.total = order_alerts(&ctx->facts, posting_view_utc(ctx->now_us));
    posting_view_render_pages(ctx, &pages);
}
