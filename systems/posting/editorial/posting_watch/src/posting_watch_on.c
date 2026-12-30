#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"

static void posting_watch_read_facts(const ev_view *view, posting_view_facts *facts) {
    *facts = (posting_view_facts){
        .posts = posting_watch_read_posts(view),
        .pubs = posting_watch_read_pubs(view),
        .drafting = posting_watch_read_drafting(view),
        .alerts = posting_watch_read_alerts(view),
        .marks = posting_watch_read_marks(view),
        .content = posting_watch_read_content(view),
        .follow = posting_watch_read_follow(view),
        .rules = posting_watch_read_rules(view),
        .week_batch = posting_watch_read_week_batch(view),
        .schedule = posting_watch_read_schedule(view),
        .messages = posting_watch_read_messages(view),
        .owners = posting_watch_read_owners(view),
        .access = posting_watch_read_access(view),
    };
}

static void posting_watch_bind_work(posting_watch_ctx *ctx) {
    ctx->facts.order = ctx->scratch == NULL ? NULL : &ctx->scratch->order;
    ctx->facts.approve_ask = ctx->scratch == NULL ? NULL : &ctx->scratch->approve_ask;
    if (ctx->scratch == NULL) return;
    ctx->work = (posting_watch_work){
        .plan_room = &ctx->scratch->plan_room,
        .planned = &ctx->scratch->planned,
        .counts = &ctx->scratch->counts,
    };
}

static bool posting_watch_load_facts(const ev_view *view, ev_out *out, posting_watch_ctx *ctx) {
    uint32_t scratch_bytes = 0;
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *raw = ev_scratch(out, &scratch_bytes);
    ctx->scratch = raw;
    ctx->tail = (ev_bytes){.bytes = tail, .len = tail_bytes};
    posting_watch_read_facts(view, &ctx->facts);
    ctx->facts.now_utc = posting_view_utc(ctx->now_us);
    posting_watch_bind_work(ctx);
    if (raw == NULL || scratch_bytes < sizeof *ctx->scratch) return false;
    posting_approve_reset(&ctx->scratch->approve_ask);
    if (ctx->tail.len != ctx->answer->tail_bytes) return false;
    return ctx->facts.access != NULL && posting_facts_all_present(&ctx->facts);
}

static posting_reply_io posting_watch_io_of(const editorial_posting_answered *event, ev_out *out) {
    return (posting_reply_io){
        .out = out,
        .conn = event->call.ticket.conn,
        .starts = event->call.starts,
        .emit_call_reply = posting_watch_emit_call_reply,
        .emit_blob_part = posting_watch_emit_io_blob_part,
        .emit_blob_close = posting_watch_emit_io_blob_close,
    };
}

void posting_watch_on_posting_answered(const ev_view *view, const ev_head *head,
                                       const editorial_posting_answered *event, ev_out *out) {
    posting_watch_ctx ctx = {
        .answer = event,
        .now_us = head != NULL ? head->time_us : INT64_MIN,
    };
    if (view == NULL || event == NULL || out == NULL) return;
    if (!posting_reply_pages_is_watch_answer(event)) return;
    ctx.reply_io = posting_watch_io_of(event, out);
    if (!posting_watch_load_facts(view, out, &ctx)) {
        posting_reply_pages_send_unavailable(&ctx.reply_io);
        return;
    }
    if (event->action == POSTING_TOOL_ALERTS) posting_watch_render_alerts(&ctx);
    else posting_watch_render_where(&ctx);
}
