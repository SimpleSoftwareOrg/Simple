#include "systems/posting/editorial/text_look/src/text_look_internal.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

bool text_look_is_ascii_alpha(uint8_t byte) { return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z'); }
bool text_look_is_ascii_digit(uint8_t byte) { return byte >= '0' && byte <= '9'; }
uint8_t text_look_ascii_lower(uint8_t byte) {
    static const uint8_t lower[26] = "abcdefghijklmnopqrstuvwxyz";
    if (byte >= 'A' && byte <= 'Z') return lower[byte - 'A'];
    return byte;
}
bool text_look_is_dom_char(uint8_t byte) {
    return text_look_is_ascii_alpha(byte) || text_look_is_ascii_digit(byte) || byte == '-' || byte == '.';
}
bool text_look_bad_prev(const uint8_t *bytes, size_t pos) {
    uint8_t prev = pos > 0u ? bytes[pos - 1u] : 0u;
    return prev == '.' || prev == '-' || prev == '@' || prev == '/';
}
bool text_look_latin_before(const uint8_t *bytes, size_t pos) {
    uint8_t prev = pos > 0u ? bytes[pos - 1u] : 0u;
    return text_look_is_ascii_alpha(prev) || text_look_is_ascii_digit(prev) || prev == '_';
}
bool text_look_is_horiz_space(const uint8_t *bytes, size_t width, uint32_t point) {
    return point == ' ' || point == '\t' || json_utf8_blank(bytes, width) != JSON_UTF8_NOT_BLANK;
}
bool text_look_is_unseen(const uint8_t *bytes, size_t len, size_t pos, size_t width) {
    static const uint8_t braille[] = {0xE2u, 0xA0u, 0x80u};
    if (width == 1u) return core_ascii_control(bytes[pos]);
    if (width == sizeof braille && memcmp(bytes + pos, braille, sizeof braille) == 0) return true;
    return json_utf8_hidden(bytes + pos, width) && !json_utf8_in_emoji(bytes, len, pos);
}
size_t text_look_decode(const uint8_t *bytes, size_t len, size_t pos, uint32_t *point) {
    return text_rules_utf8_next((text_rules_span){bytes, len}, pos, point);
}
size_t text_look_prev_width(const uint8_t *bytes, size_t cur) {
    size_t max_back = cur < UTF8_MAX_LENGTH ? cur : UTF8_MAX_LENGTH;
    for (size_t back = 1u; back <= max_back; back++) {
        if (json_utf8_seq_len(bytes + (cur - back), back) == back) return back;
    }
    return 0u;
}
bool text_look_word_start(const uint8_t *bytes, size_t pos) {
    size_t back = text_look_prev_width(bytes, pos);
    uint32_t point = 0u;
    return back == 0u || text_look_decode(bytes, pos, pos - back, &point) != back || !text_rules_is_word_cp(point);
}

static size_t text_look_valid_prefix(const uint8_t *bytes, size_t len, text_look_out *out) {
    size_t cur = 0u;
    while (cur < len) {
        size_t width = json_utf8_seq_len(bytes + cur, len - cur);
        out->looks += 1u;
        if (width == 0u) {
            out->is_broken = 1u;
            return cur;
        }
        cur += width;
    }
    return len;
}

static void text_look_set_last(text_look_ctx *ctx, uint32_t point) {
    ctx->has_left = 1u;
    ctx->last_is_digit = (point >= '0' && point <= '9') ? 1u : 0u;
}

static void text_look_set_last_at(text_look_ctx *ctx, size_t end) {
    size_t back = text_look_prev_width(ctx->bytes, end);
    uint32_t point = 0u;
    if (back > 0u && text_look_decode(ctx->bytes, end, end - back, &point) == back) text_look_set_last(ctx, point);
}

static void text_look_emit(text_look_ctx *ctx, uint8_t kind, size_t start, size_t end) {
    text_look_out *out = ctx->out;
    text_look_hit hit = {.offset = start, .length = end - start, .kind = kind};
    out->counts[kind] += 1u;
    if (out->find_count < TEXT_LOOK_FINDS_MAX) {
        out->finds[out->find_count] = hit;
        out->find_count += 1u;
    }
}

static void text_look_keep_dash(text_look_ctx *ctx, size_t start, size_t end) {
    text_look_out *out = ctx->out;
    text_look_hit hit = {.offset = start, .length = end - start, .kind = TEXT_LOOK_DASH};
    if (out->counts[TEXT_LOOK_DASH] == 0u) out->first_dash = hit;
    out->counts[TEXT_LOOK_DASH] += 1u;
    if (ctx->dash_count < TEXT_LOOK_FINDS_MAX) {
        ctx->dash_at[ctx->dash_count] = start;
        ctx->dash_count += 1u;
    }
}

static void text_look_add_dashes(text_look_ctx *ctx) {
    text_look_out *out = ctx->out;
    for (uint32_t idx = 0u; idx < ctx->dash_count && out->find_count < TEXT_LOOK_FINDS_MAX; idx++) {
        out->finds[out->find_count] = (text_look_hit){
            .offset = ctx->dash_at[idx], .length = out->first_dash.length, .kind = TEXT_LOOK_DASH};
        out->find_count += 1u;
    }
}

static uint8_t text_look_match_lc(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    if (text_look_match_scheme(ctx, pos, out_end)) return TEXT_LOOK_LINK;
    if (text_look_match_mail(ctx, pos, out_end)) return TEXT_LOOK_CONTACT;
    if (text_look_match_handle(ctx, pos, out_end)) return TEXT_LOOK_CONTACT;
    if (text_look_match_www_or_bare(ctx, pos, out_end)) return TEXT_LOOK_LINK;
    if (text_look_match_phone(ctx, pos, out_end)) return TEXT_LOOK_CONTACT;
    return TEXT_LOOK_NONE;
}

static bool text_look_take_hit(text_look_ctx *ctx, size_t pos, size_t *hit_end) {
    const uint8_t kind = text_look_match_lc(ctx, pos, hit_end);
    if (kind == TEXT_LOOK_NONE) return false;
    text_look_emit(ctx, kind, pos, *hit_end);
    text_look_set_last_at(ctx, *hit_end);
    return true;
}

static size_t text_look_step(text_look_ctx *ctx, size_t pos, size_t width, uint32_t point) {
    size_t hit_end = 0u;
    if (point == '\n' || point == '\r') {
        ctx->has_left = 0u;
        ctx->last_is_digit = 0u;
        return pos + width;
    }
    if (text_look_take_hit(ctx, pos, &hit_end)) return hit_end;
    if (text_look_match_dash(ctx, pos, &hit_end)) {
        text_look_keep_dash(ctx, pos, hit_end);
        text_look_set_last(ctx, point);
        return hit_end;
    }
    if (!text_look_is_horiz_space(ctx->bytes + pos, width, point)) text_look_set_last(ctx, point);
    return pos + width;
}

static void text_look_run(text_look_ctx *ctx) {
    size_t pos = 0u;
    while (pos < ctx->valid_len) {
        uint32_t point = 0u;
        size_t width = text_look_decode(ctx->bytes, ctx->valid_len, pos, &point);
        ctx->out->looks += 1u;
        if (width == 0u) break;
        pos = text_look_step(ctx, pos, width, point);
    }
    text_look_add_dashes(ctx);
}

void text_look_find(const text_look_ask *ask, text_look_out *out) {
    text_look_ctx ctx = {.out = out};
    if (out == NULL) return;
    memset(out, 0, sizeof *out);
    if (ask == NULL || ask->text.len == 0u) return;
    if (ask->text.ptr == NULL) {
        out->is_broken = 1u;
        return;
    }
    ctx.bytes = (const uint8_t *)ask->text.ptr;
    ctx.valid_len = text_look_valid_prefix(ctx.bytes, ask->text.len, out);
    text_look_run(&ctx);
}
