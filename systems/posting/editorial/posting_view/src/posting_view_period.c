#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static uint8_t parse_decimal_u8(const unsigned char *bytes, size_t len) {
    uint32_t value = 0;
    uint8_t out = 0;
    for (size_t idx = 0; idx < len; idx++) {
        if (bytes[idx] < '0' || bytes[idx] > '9') return 0;
        value = value * 10u + (uint32_t)(bytes[idx] - '0');
    }
    if (value <= POSTING_REASON_MAX && posting_view_narrow_u8(value, &out)) return out;
    return 0;
}

static void format_period_line(posting_view_buf *buf, const unsigned char *line, size_t len) {
    uint8_t reason;
    if (len < 36u || line[32] != ' ' || line[34] != ' ') return;
    posting_view_buf_plain(buf, (const char *)line, 32u);
    if (line[33] == '1') {
        posting_view_buf_cstr(buf, " approved\n");
        return;
    }
    reason = parse_decimal_u8(line + 35u, len - 35u);
    posting_view_buf_cstr(buf, " refused: ");
    posting_view_buf_cstr(buf, posting_view_reason_text(reason));
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_period_head(posting_view_buf *buf, const editorial_posting_answered *answer) {
    posting_view_buf_cstr(buf, "approve_period: approved=");
    posting_view_buf_u64(buf, answer->count);
    posting_view_buf_cstr(buf, " refused=");
    posting_view_buf_u64(buf, answer->refused_count);
    posting_view_buf_cstr(buf, " unlisted_in_period=");
    posting_view_buf_u64(buf, answer->revision);
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_period_lines(posting_view_buf *buf, ev_bytes tail) {
    size_t start = 0;
    if (tail.bytes == NULL) return;
    for (size_t idx = 0; idx < tail.len; idx++) {
        if (tail.bytes[idx] != '\n') continue;
        format_period_line(buf, tail.bytes + start, idx - start);
        start = idx + 1u;
    }
}

void posting_view_render_period(const posting_view_ctx *ctx) {
    size_t total = (size_t)ctx->answer->count + (size_t)ctx->answer->refused_count;
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_VIEW_LIST_CAP};
    uint8_t is_error = ctx->answer->outcome == POSTING_OUTCOME_OK ? 0u : 1u;
    format_period_head(&reply, ctx->answer);
    if (total > POSTING_VIEW_INLINE_MAX) {
        uint32_t list_len = 0;
        format_period_lines(&list, ctx->tail);
        if (!posting_view_narrow_u32(list.used, &list_len)) return;
        (void)posting_view_emit_blob(ctx, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash);
        posting_view_put_blob_ref(&reply, "list_blob", ctx->scratch->blob_hash, list_len);
        posting_view_buf_raw(&reply, "\n", 1u);
        posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, is_error);
        return;
    }
    format_period_lines(&reply, ctx->tail);
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, is_error);
}

static void render_edit_simple(posting_view_buf *buf, const posting_view_ctx *ctx) {
    posting_view_buf_cstr(buf, "Edited post ");
    posting_view_buf_hex(buf, ctx->answer->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " revision=");
    posting_view_buf_u64(buf, ctx->answer->revision);
    if (ctx->tail.len == 64u && ctx->tail.bytes != NULL) {
        posting_view_buf_cstr(buf, " text_blob=");
        posting_view_buf_plain(buf, (const char *)ctx->tail.bytes, 64u);
        posting_view_buf_cstr(buf, " bytes=");
        posting_view_buf_u64(buf, ctx->answer->count);
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

static void render_schedule_simple(posting_view_buf *buf, const posting_view_ctx *ctx) {
    posting_view_buf_cstr(buf, "Scheduled post ");
    posting_view_buf_hex(buf, ctx->answer->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " revision=");
    posting_view_buf_u64(buf, ctx->answer->revision);
    posting_view_buf_cstr(buf, " ch=");
    posting_view_buf_u64(buf, ctx->answer->count);
    posting_view_buf_cstr(buf, " due_utc=");
    posting_view_buf_i64(buf, ctx->answer->period_from_utc);
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_view_render_simple(const posting_view_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    uint8_t action = ctx->answer->action;
    if (action == POSTING_TOOL_EDIT) {
        render_edit_simple(&reply, ctx);
    } else if (action == POSTING_TOOL_SCHEDULE) {
        render_schedule_simple(&reply, ctx);
    } else {
        const char *verb = action == POSTING_TOOL_APPROVE ? "Approved post "
                           : (action == POSTING_TOOL_REJECT ? "Rejected post " : "Withdrawn post ");
        posting_view_buf_cstr(&reply, verb);
        posting_view_buf_hex(&reply, ctx->answer->post_id, EDITORIAL_ID_BYTES);
        posting_view_buf_cstr(&reply, " revision=");
        posting_view_buf_u64(&reply, ctx->answer->revision);
        posting_view_buf_raw(&reply, "\n", 1u);
    }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}
