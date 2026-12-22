#include <string.h>

#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static uint32_t parse_decimal_u32(const unsigned char *bytes, size_t len) {
    uint64_t value = 0u;
    uint32_t out = 0u;
    for (size_t idx = 0u; idx < len; idx++) {
        if (bytes[idx] < '0' || bytes[idx] > '9') return 0u;
        value = value * 10u + (uint64_t)(bytes[idx] - '0');
        if (value > UINT32_MAX) return 0u;
    }
    memcpy(&out, &value, sizeof out);
    return out;
}

static uint8_t parse_decimal_u8(const unsigned char *bytes, size_t len) {
    uint32_t value = parse_decimal_u32(bytes, len);
    uint8_t out = 0;
    return value <= POSTING_REASON_MAX && posting_view_narrow_u8(value, &out) ? out : 0u;
}

static size_t find_space(const unsigned char *bytes, size_t len) {
    for (size_t idx = 0u; idx < len; idx++) {
        if (bytes[idx] == ' ') return idx;
    }
    return len;
}

void posting_view_put_desk(posting_view_buf *buf, uint32_t count, core_str_t field) {
    posting_view_buf_cstr(buf, "desk cannot type this post (");
    posting_view_buf_u64(buf, count);
    posting_view_buf_cstr(buf, count == 1u ? " character, first field " : " characters, first field ");
    posting_view_buf_plain(buf, field.ptr, field.len);
    posting_view_buf_cstr(buf, ").\n");
}

static void format_period_desk_refusal(posting_view_buf *buf, const unsigned char *rest, size_t len) {
    size_t split = find_space(rest, len);
    uint32_t count = parse_decimal_u32(rest, split);
    if (count == 0u || split + 1u >= len) {
        posting_view_buf_cstr(buf, posting_view_reason_text(POSTING_REASON_DESK_UNTYPEABLE));
        posting_view_buf_raw(buf, "\n", 1u);
        return;
    }
    posting_view_put_desk(buf, count, (core_str_t){(const char *)(rest + split + 1u), len - split - 1u});
}

static void format_period_pictures(posting_view_buf *buf, const unsigned char *rest, size_t len) {
    size_t split = find_space(rest, len);
    uint32_t have = parse_decimal_u32(rest, split);
    uint32_t least = split + 1u < len ? parse_decimal_u32(rest + split + 1u, len - split - 1u) : 0u;
    posting_view_buf_cstr(buf, "the post has ");
    posting_view_buf_u64(buf, have);
    posting_view_buf_cstr(buf, have == 1u ? " picture, but its channel needs at least " : " pictures, but its channel needs at least ");
    posting_view_buf_u64(buf, least);
    posting_view_buf_cstr(buf, ".\n");
}

static uint32_t read_approved(const posting_view_ctx *ctx) {
    uint32_t approved = 0u;
    size_t start = 0;
    for (size_t idx = 0; ctx->tail.bytes != NULL && idx < ctx->tail.len && approved < POSTING_APPROVE_PERIOD_MAX; idx++) {
        const char *line = (const char *)ctx->tail.bytes + start;
        if (ctx->tail.bytes[idx] != '\n') continue;
        if (idx - start >= 36u && line[33] == '1' &&
            posting_fields_parse_hex((core_str_t){line, 32u}, ctx->scratch->approved_ids[approved], EDITORIAL_ID_BYTES)) {
            approved += 1u;
        }
        start = idx + 1u;
    }
    return approved;
}

static void format_period_line(posting_view_buf *buf, const unsigned char *line, size_t len) {
    size_t reason_len;
    uint8_t reason;
    if (len < 36u || line[32] != ' ' || line[34] != ' ') return;
    posting_view_buf_plain(buf, (const char *)line, 32u);
    if (line[33] == '1') { posting_view_buf_cstr(buf, " approved"); return; }
    reason_len = find_space(line + 35u, len - 35u);
    reason = parse_decimal_u8(line + 35u, reason_len);
    posting_view_buf_cstr(buf, " refused: ");
    if (reason == POSTING_REASON_DESK_UNTYPEABLE && 35u + reason_len + 1u < len) {
        format_period_desk_refusal(buf, line + 36u + reason_len, len - 36u - reason_len);
        return;
    }
    if (reason == POSTING_REASON_TOO_FEW_PICTURES && 35u + reason_len + 1u < len) {
        format_period_pictures(buf, line + 36u + reason_len, len - 36u - reason_len);
        return;
    }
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

static void format_period_lines(posting_view_buf *buf, const posting_view_ctx *ctx) {
    ev_bytes tail = ctx->tail;
    uint32_t approved = read_approved(ctx);
    uint32_t own = 0u;
    size_t start = 0;
    for (size_t idx = 0; tail.bytes != NULL && idx < tail.len; idx++) {
        if (tail.bytes[idx] != '\n') continue;
        format_period_line(buf, tail.bytes + start, idx - start);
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
    format_period_head(&reply, ctx->answer);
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
    if (ctx->tail.len > 0u && ctx->tail.bytes != NULL) {
        posting_view_buf_plain(buf, (const char *)ctx->tail.bytes, ctx->tail.len);
        posting_view_buf_raw(buf, "\n", 1u);
    }
    if (posting_view_say_scheduled(buf, ctx)) return;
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

static void render_clear_simple(posting_view_buf *buf, const posting_view_ctx *ctx) {
    posting_view_buf_cstr(buf, "Cleared stop site_id=");
    posting_view_buf_u64(buf, ctx->answer->revision);
    posting_view_buf_cstr(buf, " reason=");
    posting_view_buf_u64(buf, ctx->answer->count);
    posting_view_buf_raw(buf, "\n", 1u);
}

static void render_decision_simple(posting_view_buf *buf, const posting_view_ctx *ctx) {
    bool approved = ctx->answer->action == POSTING_TOOL_APPROVE;
    posting_view_buf_cstr(buf, approved ? "Approved post "
                               : (ctx->answer->action == POSTING_TOOL_REJECT ? "Rejected post " : "Withdrawn post "));
    posting_view_buf_hex(buf, ctx->answer->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " revision=");
    posting_view_buf_u64(buf, ctx->answer->revision);
    memcpy(ctx->scratch->approved_ids[0], ctx->answer->post_id, EDITORIAL_ID_BYTES);
    if (approved) posting_view_say_approved(buf, ctx, 0u, 1u);
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_view_render_simple(const posting_view_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    uint8_t action = ctx->answer->action;
    if (action == POSTING_TOOL_EDIT) {
        render_edit_simple(&reply, ctx);
    } else if (action == POSTING_TOOL_SCHEDULE) {
        render_schedule_simple(&reply, ctx);
    } else if (action == POSTING_TOOL_CLEAR) {
        render_clear_simple(&reply, ctx);
    } else {
        render_decision_simple(&reply, ctx);
    }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}
