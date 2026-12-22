#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static void format_period_lines(posting_view_buf *buf, const posting_view_ctx *ctx) {
    ev_bytes tail = ctx->tail;
    uint32_t approved = answer_words_approved(tail, ctx->scratch->approved_ids[0]);
    uint32_t own = 0u;
    size_t start = 0;
    for (size_t idx = 0; tail.bytes != NULL && idx < tail.len; idx++) {
        if (tail.bytes[idx] != '\n') continue;
        answer_words_period_line(buf, tail.bytes + start, idx - start);
        if (idx - start >= 36u && tail.bytes[start + 33u] == '1') {
            if (own < approved) posting_view_say_approved(buf, ctx, own, approved);
            posting_view_buf_raw(buf, "\n", 1u);
            own += 1u;
        }
        start = idx + 1u;
    }
}

void posting_view_render_period(const posting_view_ctx *ctx) {
    size_t total = (size_t)ctx->answer->count + (size_t)ctx->answer->refused_count;
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_VIEW_LIST_CAP};
    uint8_t is_error = ctx->answer->outcome == POSTING_OUTCOME_OK ? 0u : 1u;
    answer_words_period_head(&reply, ctx->answer);
    if (total > POSTING_VIEW_INLINE_MAX) {
        uint32_t list_len = 0;
        format_period_lines(&list, ctx);
        if (!posting_view_narrow_u32(list.used, &list_len)) return;
        (void)posting_view_emit_blob(ctx, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash);
        posting_view_put_blob_ref(&reply, "list_blob", ctx->scratch->blob_hash, list_len);
        posting_view_buf_raw(&reply, "\n", 1u);
    } else {
        format_period_lines(&reply, ctx);
    }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, is_error);
}

static void render_schedule(posting_view_buf *buf, const posting_view_ctx *ctx) {
    if (ctx->tail.len > 0u && ctx->tail.bytes != NULL) {
        posting_view_buf_plain(buf, (const char *)ctx->tail.bytes, ctx->tail.len);
        posting_view_buf_raw(buf, "\n", 1u);
    }
    if (posting_view_say_scheduled(buf, ctx)) return;
    answer_words_scheduled(buf, ctx->answer);
}

static void render_decision(posting_view_buf *buf, const posting_view_ctx *ctx) {
    answer_words_decided(buf, ctx->answer);
    memcpy(ctx->scratch->approved_ids[0], ctx->answer->post_id, EDITORIAL_ID_BYTES);
    if (ctx->answer->action == POSTING_TOOL_APPROVE) posting_view_say_approved(buf, ctx, 0u, 1u);
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_view_render_simple(const posting_view_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    uint8_t action = ctx->answer->action;
    if (action == POSTING_TOOL_EDIT) {
        answer_words_edited(&reply, ctx->answer, ctx->tail);
    } else if (action == POSTING_TOOL_SCHEDULE) {
        render_schedule(&reply, ctx);
    } else if (action == POSTING_TOOL_CLEAR) {
        answer_words_cleared(&reply, ctx->answer);
    } else {
        render_decision(&reply, ctx);
    }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}
