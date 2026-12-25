#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

bool posting_view_caller_is_owner(const posting_view_ctx *ctx) {
    if (ctx == NULL || ctx->facts.owners == NULL || ctx->answer == NULL) return false;
    return posting_setup_is_owner(ctx->facts.owners, &ctx->answer->call.ticket);
}

void posting_view_append_messages(posting_view_buf *buf, const posting_view_ctx *ctx) {
    const mail_waiting_for_posting *summary = &ctx->facts.messages->summary;
    posting_lines_put_messages(buf, ctx->now_us, summary->waiting_count, summary->oldest_received_utc);
}
