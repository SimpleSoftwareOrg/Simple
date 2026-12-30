#include <string.h>

#include "lib/base/core/units.h"
#include "systems/inbox/mail/inbox_view/src/inbox_view_internal.h"

enum { CHANNEL_TELEGRAM = 1, CHANNEL_PAGE_MESSAGE = 3 };

static inbox_view_audit_filter inbox_view_filter_of(const mail_inbox_answered *answer) {
    inbox_view_audit_filter filter;
    memset(&filter, 0, sizeof filter);
    memcpy(filter.thread_id, answer->thread_id, MAIL_ID_BYTES);
    filter.person = answer->audit_filter_person;
    filter.from_day = answer->from_day;
    filter.to_day = answer->to_day;
    filter.show_refused = answer->audit_show == MAIL_INBOX_SHOW_REFUSED ? 1U : 0U;
    filter.action = answer->audit_filter_action;
    filter.flags = answer->audit_filter_flags;
    return filter;
}

static void inbox_view_put_audit_rest(inbox_view_writer *writer, const inbox_view_audit_row *row) {
    inbox_view_put_cstr(writer, " | refused_folded=");
    inbox_view_put_u64(writer, row->calls);
    inbox_view_put_cstr(writer, " | since=");
    inbox_view_put_i64(writer, row->first_us);
    inbox_view_put_cstr(writer, " | outcome=");
    inbox_view_put_cstr(writer, inbox_view_outcome_name(row->outcome));
    inbox_view_put_cstr(writer, "\n");
}

static void inbox_view_put_audit_tail(inbox_view_writer *writer, const inbox_view_audit_row *row) {
    inbox_view_put_cstr(writer, " | action=");
    inbox_view_put_cstr(writer, inbox_view_action_name(row->action));
    inbox_view_put_cstr(writer, " | thread=");
    if (inbox_view_all_zero(row->thread_id, MAIL_ID_BYTES)) inbox_view_put_cstr(writer, "none");
    else inbox_view_put_hex(writer, row->thread_id, MAIL_ID_BYTES);
    inbox_view_put_cstr(writer, " | items=");
    inbox_view_put_u64(writer, row->items);
    inbox_view_put_cstr(writer, " | outcome=");
    inbox_view_put_cstr(writer, inbox_view_outcome_name(row->outcome));
    inbox_view_put_cstr(writer, "\n");
}

static void inbox_view_put_audit_row(inbox_view_writer *writer, const inbox_view_audit_row *row) {
    inbox_view_put_cstr(writer, "- ");
    inbox_view_put_i64(writer, row->time_us);
    inbox_view_put_cstr(writer, " | person=");
    inbox_view_put_u64(writer, row->person);
    inbox_view_put_cstr(writer, " | caller=");
    inbox_view_put_u64(writer, row->caller);
    if (row->rest == INBOX_VIEW_AUDIT_REST) inbox_view_put_audit_rest(writer, row);
    else inbox_view_put_audit_tail(writer, row);
}

static void inbox_view_put_audit_header(inbox_view_writer *writer, const inbox_view_audit_book *audit,
                                        bool refused, uint32_t matching) {
    inbox_view_put_cstr(writer, "audit=");
    inbox_view_put_cstr(writer, refused ? "refused" : "allowed");
    inbox_view_put_cstr(writer, " | matching=");
    inbox_view_put_u64(writer, matching);
    inbox_view_put_cstr(writer, " | older=");
    inbox_view_put_u64(writer, refused ? audit->refused_older : audit->allowed_older);
    inbox_view_put_cstr(writer, "\n");
}

static bool inbox_view_put_audit_checked(inbox_view_writer *writer, const inbox_view_audit_row *row) {
    inbox_view_writer save = *writer;
    inbox_view_put_audit_row(writer, row);
    if (!writer->overflow) return true;
    *writer = save;
    writer->overflow = true;
    return false;
}

static uint32_t inbox_view_collect_audit(const inbox_view_ctx *ctx, const inbox_view_audit_filter *filter,
                                         inbox_view_writer *writer, uint32_t *out_matching) {
    bool refused = filter->show_refused != 0U;
    uint32_t held = inbox_view_audit_held(ctx->audit, refused);
    uint32_t matching = 0;
    uint32_t shown = 0;
    for (uint32_t back = 0; back < held; back++) {
        const inbox_view_audit_row *row = inbox_view_audit_newest(ctx->audit, refused, back);
        if (!inbox_view_audit_matches(row, filter)) continue;
        matching += 1U;
        if (matching <= ctx->answer->offset || writer->overflow) continue;
        if (inbox_view_put_audit_checked(writer, row)) shown += 1U;
    }
    *out_matching = matching;
    return shown;
}

static uint32_t inbox_view_append_audit_inline(const inbox_view_ctx *ctx, const inbox_view_audit_filter *filter,
                                               inbox_view_writer *writer) {
    bool refused = filter->show_refused != 0U;
    uint32_t held = inbox_view_audit_held(ctx->audit, refused);
    uint32_t seen = 0;
    uint32_t shown = 0;
    for (uint32_t back = 0; back < held && shown < INBOX_VIEW_INLINE_ROWS; back++) {
        const inbox_view_audit_row *row = inbox_view_audit_newest(ctx->audit, refused, back);
        if (!inbox_view_audit_matches(row, filter)) continue;
        seen += 1U;
        if (seen <= ctx->answer->offset) continue;
        inbox_view_put_audit_row(writer, row);
        shown += 1U;
    }
    return shown;
}

static void inbox_view_put_audit_inline(const inbox_view_ctx *ctx, const inbox_view_audit_filter *filter,
                                        uint32_t matching) {
    inbox_view_writer writer;
    uint32_t shown;
    uint16_t rows_u16 = 0;
    inbox_view_writer_init(&writer, ctx->scratch->blob, INBOX_VIEW_INLINE_BYTES);
    inbox_view_put_audit_header(&writer, ctx->audit, filter->show_refused != 0U, matching);
    shown = inbox_view_append_audit_inline(ctx, filter, &writer);
    (void)inbox_view_narrow_u16(shown, &rows_u16);
    inbox_view_reply_buf(ctx, writer.bytes, writer.used, rows_u16);
}

void inbox_view_render_audit(const inbox_view_ctx *ctx) {
    inbox_view_audit_filter filter = inbox_view_filter_of(ctx->answer);
    inbox_view_writer writer;
    uint32_t matching = 0;
    uint32_t shown;
    inbox_view_writer_init(&writer, ctx->scratch->blob, INBOX_VIEW_BLOB_CAP);
    shown = inbox_view_collect_audit(ctx, &filter, &writer, &matching);
    if (writer.overflow || shown > INBOX_VIEW_INLINE_ROWS || writer.used > INBOX_VIEW_INLINE_BYTES) {
        uint32_t remaining = matching > ctx->answer->offset ? matching - ctx->answer->offset : 0U;
        inbox_view_reply_blob(ctx, writer.used, shown, remaining);
        return;
    }
    inbox_view_put_audit_inline(ctx, &filter, matching);
}

static void inbox_view_format_reason(inbox_view_writer *writer, uint8_t reason, int64_t detail_utc) {
    const char *base = mail_replies_reason_text(reason);
    size_t len = strlen(base);
    bool closed = reason == MAIL_REPLY_REJECT_WINDOW_CLOSED || reason == MAIL_REPLY_REJECT_RECORD_WINDOW_CLOSED;
    if (closed && detail_utc > 0 && len > 0U && base[len - 1U] == '.') {
        inbox_view_put_bytes(writer, base, len - 1U);
        inbox_view_put_cstr(writer, " (closed at ");
        inbox_view_put_i64(writer, detail_utc);
        inbox_view_put_cstr(writer, " UTC).\n");
        return;
    }
    inbox_view_put_bytes(writer, base, len);
    inbox_view_put_cstr(writer, "\n");
}

static bool inbox_view_reply_is_swept(const inbox_view_ctx *ctx, uint8_t reason) {
    const mail_reply_slot *slot;
    if (reason != MAIL_REPLY_REJECT_BAD_TRANSITION) return false;
    slot = mail_replies_find(ctx->replies, ctx->answer->reply_id);
    return slot != NULL && slot->swept != 0U;
}

void inbox_view_render_reply_reason(const inbox_view_ctx *ctx, uint8_t reason, int64_t detail_utc) {
    inbox_view_writer writer;
    if (inbox_view_reply_is_swept(ctx, reason)) {
        inbox_view_reply_text(ctx, "The reply draft text has been swept by retention and cannot be approved.\n",
                              1U, 0U);
        return;
    }
    inbox_view_writer_init(&writer, (unsigned char *)ctx->scratch->line, INBOX_VIEW_LINE_CAP);
    inbox_view_format_reason(&writer, reason, detail_utc);
    if (writer.used < INBOX_VIEW_LINE_CAP) ctx->scratch->line[writer.used] = '\0';
    inbox_view_reply_text(ctx, ctx->scratch->line, 1U, 0U);
}

static void inbox_view_render_id_action(const inbox_view_ctx *ctx, const char *prefix,
                                        const uint8_t value[MAIL_ID_BYTES]) {
    inbox_view_writer writer;
    inbox_view_writer_init(&writer, (unsigned char *)ctx->scratch->line, INBOX_VIEW_LINE_CAP);
    inbox_view_put_cstr(&writer, prefix);
    inbox_view_put_hex(&writer, value, MAIL_ID_BYTES);
    inbox_view_put_cstr(&writer, "\n");
    inbox_view_reply_buf(ctx, writer.bytes, writer.used, 1U);
}

static void inbox_view_render_unsupported_approve(const inbox_view_ctx *ctx,
                                                  const uint8_t value[MAIL_ID_BYTES]) {
    inbox_view_writer writer;
    inbox_view_writer_init(&writer, (unsigned char *)ctx->scratch->line, INBOX_VIEW_LINE_CAP);
    inbox_view_put_cstr(&writer, "approved=");
    inbox_view_put_hex(&writer, value, MAIL_ID_BYTES);
    inbox_view_put_cstr(&writer, " | not supported: outbound replies are not supported on this channel.\n");
    inbox_view_reply_buf(ctx, writer.bytes, writer.used, 1U);
}

static void inbox_view_render_reply_action(const inbox_view_ctx *ctx, uint8_t action) {
    static const char *const prefixes[] = {
        "drafted=", "drafted_model=", "rewritten=", "approved=", "withdrawn=", "resolved="};
    if (action < MAIL_INBOX_ACTION_REPLY_DRAFT || action > MAIL_INBOX_ACTION_REPLY_RESOLVE) return;
    if (action == MAIL_INBOX_ACTION_REPLY_APPROVE) {
        const mail_reply_slot *slot = mail_replies_find(ctx->replies, ctx->answer->reply_id);
        if (slot != NULL && slot->channel != CHANNEL_TELEGRAM && slot->channel != CHANNEL_PAGE_MESSAGE) {
            inbox_view_render_unsupported_approve(ctx, ctx->answer->reply_id);
            return;
        }
    }
    inbox_view_render_id_action(ctx, prefixes[action - MAIL_INBOX_ACTION_REPLY_DRAFT], ctx->answer->reply_id);
}

void inbox_view_render_action(const inbox_view_ctx *ctx) {
    const mail_inbox_answered *ans = ctx->answer;
    inbox_view_writer writer;
    if (ans->action == MAIL_INBOX_ACTION_SEEN || ans->action == MAIL_INBOX_ACTION_DISMISS) {
        inbox_view_writer_init(&writer, (unsigned char *)ctx->scratch->line, INBOX_VIEW_LINE_CAP);
        inbox_view_put_cstr(&writer, ans->action == MAIL_INBOX_ACTION_SEEN ? "seen=" : "dismissed=");
        inbox_view_put_u64(&writer, ans->items);
        inbox_view_put_cstr(&writer, "\n");
        inbox_view_reply_buf(ctx, writer.bytes, writer.used, ans->items);
        return;
    }
    inbox_view_render_reply_action(ctx, ans->action);
}

static void inbox_view_render_unchanged(const inbox_view_ctx *ctx) {
    if (!inbox_view_all_zero(ctx->answer->reply_id, MAIL_ID_BYTES)) {
        inbox_view_writer writer;
        inbox_view_writer_init(&writer, (unsigned char *)ctx->scratch->line, INBOX_VIEW_LINE_CAP);
        inbox_view_put_cstr(&writer, "Unchanged: reply ");
        inbox_view_put_hex(&writer, ctx->answer->reply_id, MAIL_ID_BYTES);
        inbox_view_put_cstr(&writer, " already exists.\n");
        inbox_view_reply_buf(ctx, writer.bytes, writer.used, 0U);
        return;
    }
    inbox_view_reply_text(ctx, "Unchanged: no matching messages to update.\n", 0U, 0U);
}

static void inbox_view_dispatch_error(const inbox_view_ctx *ctx) {
    const mail_inbox_answered *ans = ctx->answer;
    if (ans->outcome == MAIL_INBOX_OUTCOME_NOT_FOUND) {
        inbox_view_reply_text(ctx, inbox_view_not_found_text(), 1U, 0U);
    } else if (ans->outcome == MAIL_INBOX_OUTCOME_REFUSED) {
        inbox_view_reply_text(ctx, inbox_view_refused_text(), 1U, 0U);
    } else if (ans->outcome == MAIL_INBOX_OUTCOME_OWNER_ONLY) {
        inbox_view_reply_text(ctx, inbox_view_owner_only_text(ans->action), 1U, 0U);
    } else if (ans->outcome == MAIL_INBOX_OUTCOME_UNKNOWN_TOOL) {
        inbox_view_reply_text(ctx, "Refused: this tool is not in the version of the server that runs now.\n", 1U, 0U);
    } else if (ans->outcome == MAIL_INBOX_OUTCOME_BROKEN) {
        inbox_view_reply_text(ctx, "Failed: inbox is not available.\n", 1U, 0U);
    } else if (ans->outcome == MAIL_INBOX_OUTCOME_INVALID && ans->reply_reason > 0U) {
        inbox_view_render_reply_reason(ctx, ans->reply_reason, ans->detail_utc);
    } else if (ans->outcome == MAIL_INBOX_OUTCOME_INVALID) {
        inbox_view_reply_text(ctx, "Refused: invalid argument.\n", 1U, 0U);
    } else {
        inbox_view_render_unchanged(ctx);
    }
}

static bool inbox_view_ctx_ready(const inbox_view_ctx *ctx, uint32_t scratch_bytes) {
    if (ctx->scratch == NULL || scratch_bytes < sizeof *ctx->scratch) return false;
    if (ctx->messages == NULL || ctx->replies == NULL || ctx->roles == NULL) return false;
    return ctx->access != NULL && ctx->audit != NULL;
}

void inbox_view_on_answered(const ev_view *view, const ev_head *head,
                            const mail_inbox_answered *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    int64_t secs = head->time_us / CORE_MICROS_PER_SECOND;
    inbox_view_ctx ctx = {.messages = inbox_view_read_messages(view), .replies = inbox_view_read_replies(view),
                          .roles = inbox_view_read_roles(view), .access = inbox_view_read_access(view),
                          .audit = inbox_view_read_audit(view), .answer = event,
                          .scratch = ev_scratch(out, &scratch_bytes), .out = out,
                          .now_utc = head->time_us % CORE_MICROS_PER_SECOND < 0 ? secs - 1 : secs};
    if (!inbox_view_ctx_ready(&ctx, scratch_bytes)) {
        inbox_view_reply_text(&ctx, "Failed: inbox is not available.\n", 1U, 0U);
        return;
    }
    ctx.caller = inbox_view_caller_of(ctx.roles, &event->call.ticket);
    if (event->outcome != MAIL_INBOX_OUTCOME_ALLOWED) inbox_view_dispatch_error(&ctx);
    else if (event->action == MAIL_INBOX_ACTION_WAITING) inbox_view_render_waiting(&ctx);
    else if (event->action == MAIL_INBOX_ACTION_GET) inbox_view_render_get(&ctx);
    else if (event->action == MAIL_INBOX_ACTION_AUDIT) inbox_view_render_audit(&ctx);
    else inbox_view_render_action(&ctx);
}
