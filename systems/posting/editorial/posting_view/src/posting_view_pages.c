#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static void send_part(const posting_view_ctx *ctx, const posting_view_pages *pages, size_t offset, size_t limit) {
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_VIEW_LIST_CAP};
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    uint32_t list_len = 0;
    size_t shown;
    size_t listed = pages->rows(ctx, offset, POSTING_VIEW_BLOB_ROWS_MAX, &list);
    if (!posting_view_narrow_u32(list.used, &list_len)) return;
    (void)posting_view_emit_blob(ctx, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash);
    pages->head(&reply, ctx, pages->total);
    posting_lines_put_blob_ref(&reply, "list_blob", ctx->scratch->blob_hash, list_len);
    if (offset + listed < pages->total) posting_view_buf_cstr(&reply, " truncated=1");
    posting_view_buf_raw(&reply, "\n", 1u);
    reply.cap = POSTING_VIEW_REPLY_MAX - POSTING_VIEW_MORE_ROOM;
    shown = pages->rows(ctx, offset, limit, &reply);
    reply.cap = POSTING_VIEW_REPLY_MAX;
    reply.overflow = false;
    posting_view_put_more(&reply, pages->total - offset - shown, offset + shown);
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}

void posting_view_render_pages(const posting_view_ctx *ctx, const posting_view_pages *pages) {
    size_t offset = ctx->answer->revision;
    size_t limit = ctx->answer->count;
    size_t shown;
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    if (limit == 0 || limit > POSTING_VIEW_INLINE_MAX) limit = POSTING_VIEW_INLINE_MAX;
    pages->head(&reply, ctx, pages->total);
    if (offset > 0 && offset >= pages->total) posting_view_put_past_end(&reply, offset, pages->total);
    shown = pages->rows(ctx, offset, limit, &reply);
    if (offset < pages->total && offset + shown < pages->total) {
        send_part(ctx, pages, offset, limit);
        return;
    }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}
