#include "systems/posting/editorial/text_look/src/text_look_internal.h"

#include <string.h>

#include "systems/posting/editorial/text_rules/text_rules.h"

static const uint64_t TEXT_LOOK_ROLL_BASE = 0x100000001B3ULL;

static void text_look_hash_step(uint32_t point, uint32_t *one, uint32_t *two) {
    uint32_t folded = text_rules_fold_cp(point);
    *one = (*one ^ folded) * 0x01000193u;
    *two = (*two ^ folded) * 0x85EBCA6Bu;
}

static uint8_t text_look_word_sig(uint32_t one, uint32_t two) {
    uint8_t raw[4];
    uint32_t mixed = one ^ two;
    memcpy(raw, &mixed, sizeof raw);
    return raw[0];
}

static bool text_look_hash_entry(const text_look_word_entry *entry, uint32_t *one, uint32_t *two) {
    size_t cur = 0u;
    text_rules_span span = {entry->bytes, entry->length};
    *one = 0x811C9DC5u;
    *two = 0x9E3779B9u;
    if (entry->used != 1u || entry->length == 0u || entry->length > TEXT_LOOK_WORD_BYTES_MAX) return false;
    while (cur < entry->length) {
        uint32_t point = 0u;
        size_t width = text_rules_utf8_next(span, cur, &point);
        if (width == 0u || !text_rules_is_word_cp(point)) return false;
        text_look_hash_step(point, one, two);
        cur += width;
    }
    return true;
}

static bool text_look_bloom_op(text_look_filter *filter, uint32_t hash, bool set) {
    uint32_t bit = hash & TEXT_LOOK_BLOOM_MASK;
    uint64_t mask = (uint64_t)1u << (bit & 63u);
    if (set) filter->bloom[bit >> 6u] |= mask;
    return (filter->bloom[bit >> 6u] & mask) != 0u;
}

void text_look_filter_build(const text_look_ask *ask, text_look_filter *filter, uint64_t *looks) {
    size_t limit = ask->word_count > TEXT_LOOK_WORDS_MAX ? TEXT_LOOK_WORDS_MAX : ask->word_count;
    memset(filter, 0, sizeof *filter);
    if (ask->words == NULL || limit == 0u) return;
    filter->word_count = limit;
    for (size_t idx = 0u; idx < limit; idx++) {
        uint32_t one = 0u;
        uint32_t two = 0u;
        *looks += ask->words[idx].length;
        if (!text_look_hash_entry(&ask->words[idx], &one, &two)) continue;
        filter->len_mask |= (uint64_t)1u << (ask->words[idx].length - 1u);
        filter->sigs[idx] = text_look_word_sig(one, two);
        (void)text_look_bloom_op(filter, one, true);
        (void)text_look_bloom_op(filter, two, true);
    }
}

void text_look_title_init(text_look_title_win *win, core_str_t title, size_t valid_len, uint64_t *looks) {
    uint64_t hash = 0u;
    uint64_t power = 1u;
    memset(win, 0, sizeof *win);
    if (title.ptr == NULL || title.len == 0u || title.len > valid_len) return;
    win->bytes = (const uint8_t *)title.ptr;
    win->length = title.len;
    for (size_t idx = 0u; idx < title.len; idx++) {
        hash = hash * TEXT_LOOK_ROLL_BASE + (uint64_t)win->bytes[idx];
        if (idx + 1u < title.len) power *= TEXT_LOOK_ROLL_BASE;
    }
    *looks += title.len;
    win->target_hash = hash;
    win->high_pow = power;
    win->active = 1u;
}

static void text_look_title_roll(text_look_ctx *ctx, text_look_title_win *win) {
    if (win->primed == 0u) {
        for (size_t idx = 0u; idx < win->length; idx++) {
            win->win_hash = win->win_hash * TEXT_LOOK_ROLL_BASE + (uint64_t)ctx->bytes[idx];
        }
        ctx->out->looks += win->length;
        win->primed = 1u;
        return;
    }
    win->win_hash = (win->win_hash - (uint64_t)ctx->bytes[win->pos - 1u] * win->high_pow) *
                        TEXT_LOOK_ROLL_BASE + (uint64_t)ctx->bytes[win->pos + win->length - 1u];
    ctx->out->looks += 1u;
}

static bool text_look_in_title(text_look_ctx *ctx, size_t start, size_t end) {
    text_look_title_win *win = ctx->title_win;
    if (win->active == 0u) return false;
    while (win->pos <= start && win->pos + win->length <= ctx->valid_len) {
        text_look_title_roll(ctx, win);
        if (win->win_hash == win->target_hash && memcmp(ctx->bytes + win->pos, win->bytes, win->length) == 0 &&
            win->pos + win->length > win->covered_end) win->covered_end = win->pos + win->length;
        win->pos += 1u;
    }
    return end <= win->covered_end;
}

static bool text_look_word_eq(text_look_ctx *ctx, size_t start, size_t end, const text_look_word_entry *entry) {
    size_t text_pos = start;
    size_t word_pos = 0u;
    while (text_pos < end && word_pos < entry->length) {
        uint32_t text_cp = 0u;
        uint32_t word_cp = 0u;
        size_t text_w = text_look_decode(ctx->bytes, ctx->valid_len, text_pos, &text_cp);
        size_t word_w = text_look_decode(entry->bytes, entry->length, word_pos, &word_cp);
        ctx->out->looks += 1u;
        if (text_w == 0u || word_w == 0u || text_rules_fold_cp(text_cp) != text_rules_fold_cp(word_cp)) return false;
        text_pos += text_w;
        word_pos += word_w;
    }
    return text_pos == end && word_pos == entry->length;
}

static bool text_look_word_in_list(text_look_ctx *ctx, size_t start, size_t end, uint8_t sig) {
    size_t len = end - start;
    for (size_t idx = 0u; idx < ctx->filter->word_count; idx++) {
        const text_look_word_entry *entry = &ctx->ask->words[idx];
        ctx->out->looks += 1u;
        if (entry->used == 1u && entry->length == len && ctx->filter->sigs[idx] == sig &&
            text_look_word_eq(ctx, start, end, entry)) return true;
    }
    return false;
}

static size_t text_look_scan_word(text_look_ctx *ctx, size_t pos, uint32_t *one, uint32_t *two) {
    size_t cur = pos;
    while (cur < ctx->valid_len) {
        uint32_t point = 0u;
        size_t width = text_look_decode(ctx->bytes, ctx->valid_len, cur, &point);
        if (width == 0u || !text_rules_is_word_cp(point)) break;
        ctx->out->looks += 1u;
        text_look_hash_step(point, one, two);
        cur += width;
        if (cur - pos > TEXT_LOOK_WORD_BYTES_MAX) return 0u;
    }
    return cur;
}

bool text_look_match_word(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    uint32_t one = 0x811C9DC5u;
    uint32_t two = 0x9E3779B9u;
    size_t cur = 0u;
    if (ctx->filter->word_count == 0u || !text_look_word_start(ctx->bytes, pos)) return false;
    cur = text_look_scan_word(ctx, pos, &one, &two);
    if (cur <= pos || ((ctx->filter->len_mask >> (cur - pos - 1u)) & 1u) == 0u) return false;
    if (!text_look_bloom_op(ctx->filter, one, false) || !text_look_bloom_op(ctx->filter, two, false)) return false;
    if (!text_look_word_in_list(ctx, pos, cur, text_look_word_sig(one, two))) return false;
    if (text_look_in_title(ctx, pos, cur)) return false;
    *out_end = cur;
    return true;
}

static bool text_look_dash_right_ok(text_look_ctx *ctx, size_t cur) {
    uint32_t point = 0u;
    while (cur < ctx->valid_len) {
        size_t next_w = text_look_decode(ctx->bytes, ctx->valid_len, cur, &point);
        ctx->out->looks += 1u;
        if (next_w == 0u || point == '\n' || point == '\r') return false;
        if (!text_look_is_horiz_space(ctx->bytes + cur, next_w, point)) {
            return text_rules_is_word_cp(point) && !(ctx->last_is_digit != 0u && point >= '0' && point <= '9');
        }
        cur += next_w;
    }
    return false;
}

bool text_look_match_dash(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    uint32_t point = 0u;
    size_t width = text_look_decode(ctx->bytes, ctx->valid_len, pos, &point);
    if (width != 3u || (point != 0x2013u && point != 0x2014u)) return false;
    if (ctx->last_is_word == 0u || !text_look_dash_right_ok(ctx, pos + width)) return false;
    *out_end = pos + width;
    return true;
}
