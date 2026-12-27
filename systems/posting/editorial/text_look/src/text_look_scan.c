#include "systems/posting/editorial/text_look/src/text_look_internal.h"

#include <string.h>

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
bool text_look_is_horiz_space(const uint8_t *bytes, size_t width, uint32_t point) {
    return point == ' ' || point == '\t' || json_utf8_blank(bytes, width) != JSON_UTF8_NOT_BLANK;
}
bool text_look_is_unseen(const uint8_t *bytes, size_t len, size_t pos, size_t width) {
    static const uint8_t braille[] = {0xE2u, 0xA0u, 0x80u};
    if (width == 1u) return bytes[pos] < 0x20u || bytes[pos] == 0x7Fu;
    if (width == sizeof braille && memcmp(bytes + pos, braille, sizeof braille) == 0) return true;
    return json_utf8_hidden(bytes + pos, width) && !json_utf8_in_emoji(bytes, len, pos);
}
size_t text_look_decode(const uint8_t *bytes, size_t len, size_t pos, uint32_t *point) {
    return text_rules_utf8_next((text_rules_span){bytes, len}, pos, point);
}
size_t text_look_prev_width(const uint8_t *bytes, size_t cur) {
    size_t max_back = cur < 4u ? cur : 4u;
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
bool text_look_word_end(const uint8_t *bytes, size_t len, size_t end) {
    uint32_t point = 0u;
    return end >= len || text_look_decode(bytes, len, end, &point) == 0u || !text_rules_is_word_cp(point);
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

static size_t text_look_line_end(const uint8_t *bytes, size_t len, size_t start) {
    size_t cur = start;
    while (cur < len && bytes[cur] != '\n' && bytes[cur] != '\r') cur += 1u;
    return cur;
}

static void text_look_set_line(text_look_ctx *ctx, size_t start) {
    size_t end = text_look_line_end(ctx->bytes, ctx->valid_len, start);
    size_t step = (end + 1u < ctx->valid_len && ctx->bytes[end] == '\r' && ctx->bytes[end + 1u] == '\n') ? 2u : 1u;
    size_t next_start = end < ctx->valid_len ? end + step : end;
    ctx->line_start = start;
    ctx->line_end = end;
    ctx->next_line_start = next_start;
    ctx->next_line_end = text_look_line_end(ctx->bytes, ctx->valid_len, next_start);
}

static void text_look_set_last(text_look_ctx *ctx, uint32_t point) {
    ctx->last_is_word = text_rules_is_word_cp(point) ? 1u : 0u;
    ctx->last_is_digit = (point >= '0' && point <= '9') ? 1u : 0u;
}

static void text_look_set_last_at(text_look_ctx *ctx, size_t end) {
    size_t back = text_look_prev_width(ctx->bytes, end);
    uint32_t point = 0u;
    if (back > 0u && text_look_decode(ctx->bytes, end, end - back, &point) == back) text_look_set_last(ctx, point);
}

static void text_look_emit(text_look_ctx *ctx, uint8_t kind, size_t start, size_t end) {
    text_look_out *out = ctx->out;
    out->counts[kind] += 1u;
    if (out->find_count < TEXT_LOOK_FINDS_MAX) {
        out->finds[out->find_count] = (text_look_hit){.offset = start, .length = end - start, .kind = kind};
        out->find_count += 1u;
    }
    if (kind == TEXT_LOOK_LINK || kind == TEXT_LOOK_CONTACT) ctx->cur_line_lc = 1u;
}

static uint8_t text_look_match_lc(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    if (text_look_match_scheme(ctx, pos, out_end)) return TEXT_LOOK_LINK;
    if (text_look_match_mail(ctx, pos, out_end)) return TEXT_LOOK_CONTACT;
    if (text_look_match_handle(ctx, pos, out_end)) return TEXT_LOOK_CONTACT;
    if (text_look_match_www_or_bare(ctx, pos, out_end)) return TEXT_LOOK_LINK;
    if (text_look_match_phone(ctx, pos, out_end)) return TEXT_LOOK_CONTACT;
    return TEXT_LOOK_NONE;
}

static bool text_look_range_has_lc(text_look_ctx *ctx, size_t start, size_t end) {
    text_look_ctx probe = {.bytes = ctx->bytes, .valid_len = end, .out = ctx->out};
    size_t cur = start;
    while (cur < end) {
        size_t hit_end = 0u;
        uint32_t point = 0u;
        size_t width = text_look_decode(ctx->bytes, end, cur, &point);
        ctx->out->looks += 1u;
        if (text_look_match_lc(&probe, cur, &hit_end) != TEXT_LOOK_NONE) return true;
        cur += width > 0u ? width : 1u;
    }
    return false;
}

static bool text_look_range_has_price(text_look_ctx *ctx, size_t start, size_t end) {
    text_rules_answer ans = {0};
    if (end <= start) return false;
    text_rules_scan_prices((text_rules_span){ctx->bytes + start, end - start}, &ans);
    ctx->out->looks += ans.steps;
    return ans.allowed == 0u && ans.reason == TEXT_RULES_REFUSE_PRICE;
}

static bool text_look_line_has_offer(text_look_ctx *ctx, size_t word_pos) {
    bool has_lc = false;
    if (ctx->offer_checked != 0u) return ctx->line_has_offer != 0u;
    has_lc = ctx->cur_line_lc != 0u || text_look_range_has_lc(ctx, word_pos, ctx->line_end);
    if (!has_lc && ctx->next_line_start < ctx->valid_len && ctx->cached_next_known == 0u) {
        ctx->cached_next_lc = text_look_range_has_lc(ctx, ctx->next_line_start, ctx->next_line_end) ? 1u : 0u;
        ctx->cached_next_known = 1u;
    }
    if (!has_lc) has_lc = ctx->cached_next_lc != 0u || text_look_range_has_price(ctx, ctx->line_start, ctx->next_line_end);
    ctx->line_has_offer = has_lc ? 1u : 0u;
    ctx->offer_checked = 1u;
    return has_lc;
}

static size_t text_look_emit_at(text_look_ctx *ctx, uint8_t kind, size_t pos, size_t end) {
    text_look_emit(ctx, kind, pos, end);
    if (kind == TEXT_LOOK_DASH) {
        ctx->last_is_word = 0u;
        ctx->last_is_digit = 0u;
    } else {
        text_look_set_last_at(ctx, end);
    }
    return end;
}

static size_t text_look_try_hit(text_look_ctx *ctx, size_t pos, uint8_t *matched) {
    size_t hit_end = 0u;
    uint8_t kind = text_look_match_lc(ctx, pos, &hit_end);
    *matched = 1u;
    if (kind != TEXT_LOOK_NONE) return text_look_emit_at(ctx, kind, pos, hit_end);
    if (text_look_match_dash(ctx, pos, &hit_end)) return text_look_emit_at(ctx, TEXT_LOOK_DASH, pos, hit_end);
    if (text_look_match_word(ctx, pos, &hit_end)) {
        kind = text_look_line_has_offer(ctx, hit_end) ? TEXT_LOOK_WORD_OFFER : TEXT_LOOK_WORD;
        return text_look_emit_at(ctx, kind, pos, hit_end);
    }
    *matched = 0u;
    return pos;
}

static size_t text_look_next_line(text_look_ctx *ctx, size_t pos) {
    size_t step = (pos + 1u < ctx->valid_len && ctx->bytes[pos] == '\r' && ctx->bytes[pos + 1u] == '\n') ? 2u : 1u;
    text_look_set_line(ctx, pos + step);
    ctx->cur_line_lc = ctx->cached_next_lc;
    ctx->cached_next_known = 0u;
    ctx->cached_next_lc = 0u;
    ctx->offer_checked = 0u;
    ctx->line_has_offer = 0u;
    ctx->last_is_word = 0u;
    ctx->last_is_digit = 0u;
    return pos + step;
}

static size_t text_look_step(text_look_ctx *ctx, size_t pos, size_t width, uint32_t point) {
    uint8_t matched = 0u;
    size_t hit_end = 0u;
    if (point == '\n' || point == '\r') return text_look_next_line(ctx, pos);
    hit_end = text_look_try_hit(ctx, pos, &matched);
    if (matched != 0u) return hit_end;
    if (!text_look_is_horiz_space(ctx->bytes + pos, width, point)) text_look_set_last(ctx, point);
    return pos + width;
}

static void text_look_run(text_look_ctx *ctx) {
    size_t pos = 0u;
    text_look_set_line(ctx, 0u);
    while (pos < ctx->valid_len) {
        uint32_t point = 0u;
        size_t width = text_look_decode(ctx->bytes, ctx->valid_len, pos, &point);
        ctx->out->looks += 1u;
        if (width == 0u) break;
        pos = text_look_step(ctx, pos, width, point);
    }
}

void text_look_find(const text_look_ask *ask, text_look_out *out) {
    uint8_t word_sigs[TEXT_LOOK_WORDS_MAX];
    text_look_title_win title_win;
    text_look_ctx ctx = {.ask = ask, .out = out, .word_sigs = word_sigs, .title_win = &title_win};
    if (out == NULL) return;
    memset(out, 0, sizeof *out);
    if (ask == NULL || ask->text.len == 0u) return;
    if (ask->text.ptr == NULL) {
        out->is_broken = 1u;
        return;
    }
    ctx.bytes = (const uint8_t *)ask->text.ptr;
    ctx.valid_len = text_look_valid_prefix(ctx.bytes, ask->text.len, out);
    ctx.word_count = text_look_sigs_init(ask, word_sigs, &out->looks);
    text_look_title_init(&title_win, ask->title, ctx.valid_len, &out->looks);
    text_look_run(&ctx);
}
