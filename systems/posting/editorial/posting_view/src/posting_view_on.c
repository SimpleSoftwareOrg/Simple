#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static void read_view_facts(const ev_view *view, posting_view_facts *facts) {
    *facts = (posting_view_facts){
        .posts = posting_view_read_posts(view),
        .pubs = posting_view_read_pubs(view),
        .drafting = posting_view_read_drafting(view),
        .alerts = posting_view_read_alerts(view),
        .marks = posting_view_read_marks(view),
        .content = posting_view_read_content(view),
        .follow = posting_view_read_follow(view),
        .rules = posting_view_read_rules(view),
        .week_batch = posting_view_read_week_batch(view),
        .schedule = posting_view_read_schedule(view),
        .messages = posting_view_read_messages(view),
        .owners = posting_view_read_owners(view),
        .access = posting_view_read_access(view),
    };
}

static bool load_view_facts(const ev_view *view, ev_out *out, posting_view_ctx *ctx) {
    uint32_t scratch_bytes = 0;
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *raw = ev_scratch(out, &scratch_bytes);
    posting_view_show_scratch *show_area = raw;
    ctx->scratch = raw;
    ctx->show_work = raw == NULL ? NULL : &show_area->work;
    ctx->show_input = raw == NULL ? NULL : &show_area->show_input;
    ctx->show_prices = raw == NULL ? NULL : show_area->show_prices;
    ctx->tail = (ev_bytes){.bytes = tail, .len = tail_bytes};
    read_view_facts(view, &ctx->facts);
    ctx->facts.now_utc = posting_view_utc(ctx->now_us);
    ctx->facts.order = ctx->scratch == NULL ? NULL : &ctx->scratch->order;
    ctx->facts.approve_ask = ctx->scratch == NULL ? NULL : &ctx->scratch->approve_ask;
    if (raw == NULL || scratch_bytes < sizeof *ctx->scratch) return false;
    posting_approve_reset(&ctx->scratch->approve_ask);
    if (ctx->tail.len != ctx->answer->tail_bytes) return false;
    return ctx->facts.access != NULL && posting_facts_all_present(&ctx->facts);
}

static bool carries_words(const posting_view_ctx *ctx) {
    return ctx->answer->reason != POSTING_REASON_DESK_UNTYPEABLE && ctx->tail.len > 0u && ctx->tail.bytes != NULL;
}

static void send_words(const posting_view_ctx *ctx) {
    posting_view_buf buf = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    posting_page_put_answer_words(&buf, ctx->tail);
    posting_view_append_rights(ctx, &buf, posting_view_rights_refused_schedule(ctx));
    posting_reply_pages_send_text(ctx->reply_io, (core_str_t){buf.data, buf.used}, 1u);
}

static void send_table_refusal(const posting_view_ctx *ctx) {
    posting_view_buf buf = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    const posts_entry *entry = posts_find(ctx->facts.posts, ctx->answer->post_id);
    const char *stale = entry == NULL ? NULL : posts_stale_text(ctx->answer->action, entry->state, ctx->answer->reason);
    if (stale == NULL && entry != NULL) stale = posts_closed_text(ctx->answer->action, entry->state, ctx->answer->reason);
    if (ctx->answer->reason == POSTING_REASON_DESK_UNTYPEABLE && ctx->answer->revision > 0u &&
        ctx->tail.len > 0u && ctx->tail.bytes != NULL) {
        posting_view_buf_cstr(&buf, "Refused: ");
        answer_words_desk(&buf, ctx->answer->revision, (core_str_t){(const char *)ctx->tail.bytes, ctx->tail.len});
        posting_reply_pages_send_text(ctx->reply_io, (core_str_t){buf.data, buf.used}, 1u);
        return;
    }
    if (!posting_view_put_withdrawn_refusal(ctx, &buf)) {
        if (stale != NULL) posting_view_buf_cstr(&buf, stale);
        else answer_words_reason(&buf, ctx->answer->reason);
    }
    posting_view_buf_raw(&buf, "\n", 1u);
    posting_view_append_rights(ctx, &buf, posting_view_rights_refused_schedule(ctx));
    posting_reply_pages_send_text(ctx->reply_io, (core_str_t){buf.data, buf.used}, 1u);
}

static void send_refusal(const posting_view_ctx *ctx) {
    if (carries_words(ctx)) {
        send_words(ctx);
        return;
    }
    send_table_refusal(ctx);
}

static void dispatch_ok(const posting_view_ctx *ctx) {
    uint8_t action = ctx->answer->action;
    if (action == POSTING_TOOL_WAITING) { posting_view_render_waiting(ctx); return; }
    if (action == POSTING_TOOL_SHOW) { posting_view_render_show(ctx); return; }
    if (action == POSTING_TOOL_APPROVE_PERIOD) { posting_view_render_period(ctx); return; }
    if (action == POSTING_TOOL_WAITING_ALL) { posting_view_render_waiting_all(ctx); return; }
    posting_view_render_simple(ctx);
}

static posting_reply_io view_io_of(const editorial_posting_answered *event, ev_out *out) {
    return (posting_reply_io){
        .out = out,
        .conn = event->call.ticket.conn,
        .starts = event->call.starts,
        .emit_call_reply = posting_view_emit_call_reply,
        .emit_blob_part = posting_view_emit_io_blob_part,
        .emit_blob_close = posting_view_emit_io_blob_close,
    };
}

void posting_view_send_reply(const posting_reply_io *reply_io, const rows_reply *reply) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(reply, reply_io->conn, &fixed);
    unsigned char *tail = reply_io->emit_call_reply(reply_io->out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0) rows_fill_asked(reply, &fixed, tail);
    ev_commit(reply_io->out);
}

void posting_view_on_posting_answered(const ev_view *view, const ev_head *head,
                                      const editorial_posting_answered *event, ev_out *out) {
    posting_reply_io reply_io;
    posting_view_ctx ctx = {.answer = event, .out = out, .now_us = head != NULL ? head->time_us : INT64_MIN};
    if (view == NULL || event == NULL || out == NULL || posting_reply_pages_is_watch_answer(event)) return;
    reply_io = view_io_of(event, out);
    ctx.reply_io = &reply_io;
    if (!load_view_facts(view, out, &ctx)) {
        posting_reply_pages_send_unavailable(&reply_io);
        return;
    }
    if (event->outcome == POSTING_OUTCOME_OK) {
        dispatch_ok(&ctx);
        return;
    }
    if (event->action == POSTING_TOOL_APPROVE_PERIOD && event->tail_bytes > 0) {
        posting_view_render_period(&ctx);
        return;
    }
    send_refusal(&ctx);
}

void posting_view_on_io_blob_stored(const ev_view *view, const ev_head *head,
                                    const io_blob_stored *event, ev_out *out) {
    (void)view;
    (void)head;
    (void)event;
    (void)out;
}
