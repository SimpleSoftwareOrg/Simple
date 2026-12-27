#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"

static size_t posting_watch_order_alerts(const posting_watch_ctx *ctx) {
    posting_watch_walk walk;
    posting_watch_walk_row row;
    size_t shown = 0u;
    posting_watch_prepare(ctx);
    posting_watch_walk_open(&walk, ctx);
    while (posting_watch_walk_next(&walk, &row)) shown += 1u;
    return shown;
}

static posting_order_key posting_watch_next_alert(const posting_watch_ctx *ctx, const posting_order_key *cursor) {
    posting_watch_walk walk;
    posting_watch_walk_row row;
    posting_order_key best = {0};
    posting_watch_walk_open(&walk, ctx);
    while (posting_watch_walk_next(&walk, &row)) {
        posting_order_key cand = {.rank = row.rank, .stamp = row.stamp, .slot = row.slot,
                                  .kind = row.alert_kind, .active = 1u};
        memcpy(cand.item_id, row.item_id, EDITORIAL_ID_BYTES);
        posting_order_consider(&cand, cursor, &best);
    }
    return best;
}

static void posting_watch_count_drafts(const posting_view_facts *facts, need_words_drafts *drafts) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posts_entry *entry;
        uint8_t verdict;
        if (facts->order->draft_member[slot] != drafts->channel) continue;
        entry = posts_find(facts->posts, facts->alerts->records[slot].post_id);
        drafts->count += 1u;
        if (posting_view_lacks_picture(facts, entry)) {
            drafts->no_picture += 1u;
            continue;
        }
        verdict = posting_facts_may_approve(facts, entry);
        if (verdict == POSTING_APPROVE_TAKES) drafts->can_approve += 1u;
        else if (verdict == POSTING_APPROVE_REFUSES) drafts->refused += 1u;
    }
}

static bool posting_watch_put_drafts_line(posting_view_buf *buf, const posting_watch_ctx *ctx, const posting_alert_record *record) {
    const posting_view_facts *facts = &ctx->facts;
    need_words_drafts drafts = {.channel = facts->order->draft_member[record - facts->alerts->records]};
    if (drafts.channel == 0) return false;
    posting_watch_count_drafts(facts, &drafts);
    need_words_put_drafts(buf, &drafts);
    posting_names_append_tail(buf, facts, posts_find(facts->posts, record->post_id), " channel_name=");
    posting_view_buf_raw(buf, "\n", 1u);
    return true;
}

static void posting_watch_format_identity(posting_view_buf *buf, const posting_watch_ctx *ctx,
                                          const posting_alert_record *record) {
    posting_answer_lines_alert_id(buf, record, posting_watch_event_of(&ctx->facts, record));
    posting_view_put_alert_reason(buf, &ctx->facts, record);
}

static void posting_watch_format_names(posting_view_buf *buf, const posting_watch_ctx *ctx,
                                       const posting_alert_record *record) {
    posting_alert_action action = posting_alerts_action(record->kind, record->reason,
                                                        posting_alerts_has_post(record));
    bool numbered = record->kind == POSTING_ALERT_PUB_ATTENTION || action.arg == POSTING_ALERT_ARG_CHANNEL;
    if (!posting_alerts_has_post(record)) return;
    posting_names_append_tail(buf, &ctx->facts, posts_find(ctx->facts.posts, record->post_id),
                              numbered ? " channel_name=" : " channel=");
}

static void posting_watch_format_address(posting_view_buf *buf, const posting_watch_ctx *ctx,
                                         const posting_alert_record *record) {
    const publications_record *pub = publications_by_id(ctx->facts.pubs, record->subject);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION) return;
    posting_answer_lines_alert_addr(buf, publications_url(ctx->facts.pubs, pub),
                                    publications_remote_id(ctx->facts.pubs, pub),
                                    posting_alerts_is_refusal(record->reason));
}

static void posting_watch_put_planned(posting_view_buf *buf, const posting_watch_ctx *ctx, const posting_alert_record *record) {
    bool lost = record->kind == POSTING_ALERT_APPROVAL_LOST;
    if (!lost && record->kind != POSTING_ALERT_POST_MISSED && record->kind != POSTING_ALERT_POST_FAILED) return;
    (void)posting_names_append_time(buf, &ctx->facts, record->due_utc, " planned=");
    if (lost && posting_view_utc(ctx->now_us) >= record->due_utc) posting_view_buf_cstr(buf, ", the time has passed");
}

static void posting_watch_put_draft_time(posting_view_buf *buf, const posting_watch_ctx *ctx, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(ctx->facts.posts, record->post_id);
    posting_when_plan plan = {0};
    if (entry != NULL) plan = posting_facts_proposal_of(&ctx->facts, ctx->work.plan_room, ctx->now_us, entry);
    posting_answer_lines_put_proposed(buf, &plan);
}

static void posting_watch_put_stopped_planned(posting_view_buf *buf, const posting_watch_ctx *ctx,
                                              const posting_alert_record *record) {
    uint32_t held;
    if (record->kind != POSTING_ALERT_CHANNEL_HALTED && record->kind != POSTING_ALERT_REFRESH_FAILED) return;
    if (record != posting_alerts_stop_of(ctx->facts.alerts, record->channel)) return;
    held = posting_watch_stopped_planned_count(ctx->work.planned, record);
    if (held == 0u) return;
    posting_view_buf_cstr(buf, " planned_posts=");
    posting_view_buf_u64(buf, held);
}

static void posting_watch_format_alert(posting_view_buf *buf, const posting_watch_ctx *ctx,
                                       const posting_alert_record *record) {
    if (posting_rows_put_not_sent(buf, &ctx->facts, record) || posting_watch_put_drafts_line(buf, ctx, record)) return;
    posting_watch_format_identity(buf, ctx, record);
    posting_alerts_put_week(buf, record);
    posting_watch_put_planned(buf, ctx, record);
    if (record->kind == POSTING_ALERT_DRAFT_WAIT) posting_watch_put_draft_time(buf, ctx, record);
    posting_alerts_put_times(buf, record);
    posting_watch_put_stopped_planned(buf, ctx, record);
    posting_view_put_alert_action(buf, &ctx->facts, record);
    posting_watch_format_address(buf, ctx, record);
    posting_watch_format_names(buf, ctx, record);
    if (record->kind == POSTING_ALERT_PUB_ATTENTION) approval_words_moved_button(buf, ctx->facts.content, record->post_id);
    if (posting_alerts_has_post(record)) posting_facts_put_side(buf, &ctx->facts, posts_find(ctx->facts.posts, record->post_id));
    posting_view_buf_raw(buf, "\n", 1u);
}

static bool posting_watch_append_alert(posting_view_buf *buf, const posting_watch_ctx *ctx, uint32_t slot) {
    size_t mark = buf->used;
    if (slot < POSTING_ALERTS_CAP) posting_watch_format_alert(buf, ctx, &ctx->facts.alerts->records[slot]);
    else posting_watch_more_put(buf, ctx, slot);
    if (!buf->overflow) return true;
    buf->used = mark;
    return false;
}

static size_t posting_watch_collect_alerts(const void *raw_ctx, size_t offset, size_t cap, posting_view_buf *buf) {
    const posting_watch_ctx *ctx = raw_ctx;
    posting_order_key cursor = {0};
    size_t emitted = 0;
    for (size_t step = 0; emitted < cap; step++) {
        cursor = posting_watch_next_alert(ctx, &cursor);
        if (cursor.active == 0) break;
        if (step < offset) continue;
        if (!posting_watch_append_alert(buf, ctx, cursor.slot)) break;
        emitted += 1u;
    }
    return emitted;
}

static void posting_watch_alerts_head(posting_view_buf *buf, const void *raw_ctx, size_t total) {
    const posting_watch_ctx *ctx = raw_ctx;
    posting_answer_lines_put_alerts_head(buf, total, posting_alerts_dropped(ctx->facts.alerts));
}

void posting_watch_render_alerts(const posting_watch_ctx *ctx) {
    posting_reply_buffers buffers = {
        .list_buf = ctx->scratch->list_buf, .list_cap = POSTING_WATCH_LIST_CAP,
        .reply_buf = ctx->scratch->reply_buf, .reply_cap = POSTING_WATCH_REPLY_MAX,
        .blob_hash = ctx->scratch->blob_hash,
    };
    posting_reply_pages_spec pages = {
        .ctx = ctx, .head = posting_watch_alerts_head, .rows = posting_watch_collect_alerts,
        .total = posting_watch_order_alerts(ctx), .offset = ctx->answer->revision, .limit = ctx->answer->count,
    };
    posting_reply_pages_render(&ctx->reply_io, &buffers, &pages);
}
