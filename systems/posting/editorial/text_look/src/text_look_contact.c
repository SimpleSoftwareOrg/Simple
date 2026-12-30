#include "systems/posting/editorial/text_look/src/text_look_internal.h"

enum {
    TEXT_LOOK_LOCAL_MAX = 64,
    TEXT_LOOK_DOM_MAX = 253,
    TEXT_LOOK_LAST_LABEL_LETTERS_MAX = 24,
    TEXT_LOOK_HANDLE_MIN = 3,
    TEXT_LOOK_HANDLE_MAX = 32
};

static bool text_look_local_char(uint8_t byte) {
    return text_look_is_dom_char(byte) || byte == '_' || byte == '%' || byte == '+';
}

static bool text_look_local_end_ok(text_look_ctx *ctx, size_t pos, size_t cur, uint8_t prev) {
    if (cur >= ctx->valid_len || ctx->bytes[cur] != '@') {
        ctx->mail_no_at_end = cur;
        return false;
    }
    return cur > pos && prev != '.' && cur - pos <= TEXT_LOOK_LOCAL_MAX;
}

static size_t text_look_scan_local(text_look_ctx *ctx, size_t pos) {
    size_t cur = pos;
    uint8_t prev = 0u;
    while (cur < ctx->valid_len && text_look_local_char(ctx->bytes[cur])) {
        ctx->out->looks += 1u;
        if (ctx->bytes[cur] == '.' && (cur == pos || prev == '.')) return 0u;
        prev = ctx->bytes[cur];
        cur += 1u;
    }
    return text_look_local_end_ok(ctx, pos, cur, prev) ? cur : 0u;
}

static bool text_look_mail_dom_ok(text_look_ctx *ctx, size_t dom_start, size_t *out_end) {
    size_t last_start = 0u;
    uint32_t dots = 0u;
    size_t end = text_look_scan_domain(ctx, dom_start, &last_start, &dots);
    if (end == 0u || dots == 0u || end - dom_start > TEXT_LOOK_DOM_MAX) return false;
    size_t letters = text_look_letters(ctx->bytes, last_start, end);
    if (letters < TEXT_LOOK_LAST_LABEL_LETTERS_MIN || letters > TEXT_LOOK_LAST_LABEL_LETTERS_MAX) return false;
    if (end < ctx->valid_len && ctx->bytes[end] == '@') return false;
    *out_end = end;
    return true;
}

bool text_look_match_mail(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    size_t at_pos = 0u;
    if (pos < ctx->mail_no_at_end || text_look_latin_before(ctx->bytes, pos)) return false;
    if (text_look_bad_prev(ctx->bytes, pos) && ctx->bytes[pos - 1u] != '/') return false;
    at_pos = text_look_scan_local(ctx, pos);
    return at_pos != 0u && text_look_mail_dom_ok(ctx, at_pos + 1u, out_end);
}

static bool text_look_handle_char(uint8_t byte) {
    return text_look_is_ascii_alpha(byte) || text_look_is_ascii_digit(byte) || byte == '_' || byte == '.';
}

static bool text_look_handle_ok(text_look_ctx *ctx, size_t pos) {
    if (ctx->bytes[pos] != '@' || pos < ctx->handle_skip_end) return false;
    return !text_look_latin_before(ctx->bytes, pos) && (pos == 0u || ctx->bytes[pos - 1u] != '@');
}

bool text_look_match_handle(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    size_t cur = pos + 1u;
    size_t end = 0u;
    if (!text_look_handle_ok(ctx, pos)) return false;
    while (cur < ctx->valid_len && text_look_handle_char(ctx->bytes[cur])) {
        ctx->out->looks += 1u;
        cur += 1u;
    }
    end = cur;
    while (end > pos + 1u && ctx->bytes[end - 1u] == '.') end -= 1u;
    if (end - (pos + 1u) < TEXT_LOOK_HANDLE_MIN || end - (pos + 1u) > TEXT_LOOK_HANDLE_MAX) {
        ctx->handle_skip_end = cur;
        return false;
    }
    *out_end = end;
    return true;
}
