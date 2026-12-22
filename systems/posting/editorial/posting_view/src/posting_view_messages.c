#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

void posting_view_messages_on_summary(void *raw_state, const ev_head *head, const mail_waiting_for_posting *event) {
    posting_view_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->waiting_count > MAIL_WAITING_MESSAGES_MAX) return;
    if (event->replies_pending_count > MAIL_WAITING_REPLIES_MAX) return;
    state->summary = *event;
}

bool posting_view_caller_is_owner(const posting_view_ctx *ctx) {
    if (ctx == NULL || ctx->facts.owners == NULL || ctx->answer == NULL) return false;
    return posting_setup_is_owner(ctx->facts.owners, &ctx->answer->call.ticket);
}

static uint64_t messages_age_s(const posting_view_ctx *ctx, const mail_waiting_for_posting *summary) {
    int64_t now_s;
    if (summary->waiting_count == 0 || ctx->now_us == INT64_MIN || summary->oldest_received_utc == INT64_MIN) return 0;
    now_s = ctx->now_us / 1000000;
    if (now_s < summary->oldest_received_utc) return 0;
    return (uint64_t)now_s - (uint64_t)summary->oldest_received_utc;
}

void posting_view_append_messages(posting_view_buf *buf, const posting_view_ctx *ctx) {
    const mail_waiting_for_posting *summary = &ctx->facts.messages->summary;
    posting_view_buf_cstr(buf, "messages count=");
    posting_view_buf_u64(buf, summary->waiting_count);
    posting_view_buf_cstr(buf, " oldest_age_s=");
    posting_view_buf_u64(buf, messages_age_s(ctx, summary));
    if (summary->waiting_count == 0) {
        posting_view_buf_cstr(buf, " action=none\n");
        return;
    }
    posting_view_buf_cstr(buf, " action=inbox_waiting\n");
}
