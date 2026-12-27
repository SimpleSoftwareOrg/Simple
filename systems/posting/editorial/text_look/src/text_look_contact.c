#include "systems/posting/editorial/text_look/src/text_look_internal.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

enum {
    TEXT_LOOK_LOCAL_MAX = 64,
    TEXT_LOOK_DOM_MAX = 253,
    TEXT_LOOK_HANDLE_MIN = 3,
    TEXT_LOOK_HANDLE_MAX = 32,
    TEXT_LOOK_PHONE_MIN = 8,
    TEXT_LOOK_PHONE_MAX = 14
};

static bool text_look_in_range(uint32_t value, uint32_t low, uint32_t high) {
    return value >= low && value <= high;
}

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

static bool text_look_mail_tld_ok(const uint8_t *bytes, size_t start, size_t end) {
    if (end < start + 2u || end - start > 24u) return false;
    for (size_t idx = start; idx < end; idx++) {
        if (!text_look_is_ascii_alpha(bytes[idx])) return false;
    }
    return true;
}

static bool text_look_mail_dom_ok(text_look_ctx *ctx, size_t dom_start, size_t *out_end) {
    size_t last_start = 0u;
    uint32_t dots = 0u;
    size_t end = text_look_scan_domain(ctx, dom_start, &last_start, &dots);
    if (end == 0u || dots == 0u || end - dom_start > TEXT_LOOK_DOM_MAX) return false;
    if (!text_look_mail_tld_ok(ctx->bytes, last_start, end)) return false;
    if (end < ctx->valid_len && ctx->bytes[end] == '@') return false;
    if (!text_look_word_end(ctx->bytes, ctx->valid_len, end)) return false;
    *out_end = end;
    return true;
}

bool text_look_match_mail(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    size_t at_pos = 0u;
    if (pos < ctx->mail_no_at_end || !text_look_word_start(ctx->bytes, pos)) return false;
    if (text_look_bad_prev(ctx->bytes, pos)) return false;
    at_pos = text_look_scan_local(ctx, pos);
    return at_pos != 0u && text_look_mail_dom_ok(ctx, at_pos + 1u, out_end);
}

static bool text_look_handle_char(uint8_t byte) {
    return text_look_is_ascii_alpha(byte) || text_look_is_ascii_digit(byte) || byte == '_' || byte == '.';
}

static bool text_look_handle_ok(text_look_ctx *ctx, size_t pos) {
    if (ctx->bytes[pos] != '@' || pos < ctx->handle_skip_end) return false;
    return text_look_word_start(ctx->bytes, pos) && (pos == 0u || ctx->bytes[pos - 1u] != '@');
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
    if (!text_look_word_end(ctx->bytes, ctx->valid_len, end)) return false;
    *out_end = end;
    return true;
}

typedef struct text_look_phone_state {
    size_t pos;
    size_t cur;
    size_t end;
    uint32_t digits;
    uint32_t groups;
    uint32_t group_lens[4];
    uint32_t group_vals[4];
    uint8_t seps[4];
    uint8_t has_plus;
    uint8_t has_paren;
    uint8_t reserved[2];
} text_look_phone_state;

static bool text_look_is_phone_sep(uint8_t byte) {
    return byte == ' ' || byte == '.' || byte == '-' || byte == '/';
}

static bool text_look_prev_currency(const uint8_t *bytes, size_t pos) {
    if (pos >= 1u && bytes[pos - 1u] == '$') return true;
    if (pos >= 2u && bytes[pos - 2u] == 0xC2u && bytes[pos - 1u] == 0xA3u) return true;
    return pos >= 3u && bytes[pos - 3u] == 0xE2u && bytes[pos - 2u] == 0x82u && bytes[pos - 1u] == 0xACu;
}

static bool text_look_phone_prev_ok(const uint8_t *bytes, size_t pos, uint8_t byte) {
    if (pos == 0u) return true;
    if (byte == '+') return bytes[pos - 1u] != '+';
    if (bytes[pos - 1u] == ':') return false;
    return !text_look_is_phone_sep(bytes[pos - 1u]) || bytes[pos - 1u] == ' ';
}

static bool text_look_phone_lead_ok(text_look_ctx *ctx, size_t pos) {
    uint8_t byte = ctx->bytes[pos];
    if (pos < ctx->phone_skip_end || (byte != '+' && byte != '0')) return false;
    if (!text_look_word_start(ctx->bytes, pos) || text_look_prev_currency(ctx->bytes, pos)) return false;
    return text_look_phone_prev_ok(ctx->bytes, pos, byte);
}

static uint32_t text_look_cap_group_len(size_t len) {
    if (len == 1u) return 1u;
    if (len == 2u) return 2u;
    if (len == 3u) return 3u;
    if (len == 4u) return 4u;
    return 5u;
}

static size_t text_look_phone_group(text_look_ctx *ctx, text_look_phone_state *state) {
    size_t len = 0u;
    uint32_t val = 0u;
    while (state->cur < ctx->valid_len && text_look_is_ascii_digit(ctx->bytes[state->cur])) {
        ctx->out->looks += 1u;
        if (len < 4u) val = val * 10u + (uint32_t)(ctx->bytes[state->cur] - '0');
        len += 1u;
        state->digits += 1u;
        state->cur += 1u;
    }
    if (len > 0u && state->groups < 4u) {
        state->group_lens[state->groups] = text_look_cap_group_len(len);
        state->group_vals[state->groups] = val;
    }
    if (len > 0u) state->groups += 1u;
    return len;
}

static bool text_look_is_ddmm(const uint8_t *bytes, size_t len, size_t start, size_t dot_pos) {
    if (dot_pos - start > 2u || dot_pos + 2u >= len || bytes[dot_pos] != '.') return false;
    if (!text_look_is_ascii_digit(bytes[dot_pos + 1u]) || !text_look_is_ascii_digit(bytes[dot_pos + 2u])) return false;
    return dot_pos + 3u >= len || !text_look_is_dom_char(bytes[dot_pos + 3u]);
}

static bool text_look_next_is_time_or_price(text_look_ctx *ctx, size_t start) {
    size_t cur = start;
    size_t tail = ctx->valid_len - start;
    text_rules_answer ans = {0};
    while (cur < ctx->valid_len && text_look_is_ascii_digit(ctx->bytes[cur])) cur += 1u;
    ctx->out->looks += cur - start;
    if (cur == start) return false;
    if (cur < ctx->valid_len && ctx->bytes[cur] == ':') return true;
    if (text_look_is_ddmm(ctx->bytes, ctx->valid_len, start, cur)) return true;
    if (tail > (cur - start) + 16u) tail = (cur - start) + 16u;
    text_rules_scan_prices((text_rules_span){ctx->bytes + start, tail}, &ans);
    ctx->out->looks += ans.steps;
    return ans.allowed == 0u && ans.reason == TEXT_RULES_REFUSE_PRICE && ans.match_offset == 0u;
}

static bool text_look_take_sep_byte(text_look_ctx *ctx, text_look_phone_state *state, uint8_t *sep) {
    if (state->cur >= ctx->valid_len || !text_look_is_phone_sep(ctx->bytes[state->cur])) return true;
    *sep = ctx->bytes[state->cur];
    if (*sep == ' ' && state->digits >= TEXT_LOOK_PHONE_MIN && text_look_next_is_time_or_price(ctx, state->cur + 1u)) {
        return false;
    }
    state->cur += 1u;
    return true;
}

static bool text_look_phone_sep(text_look_ctx *ctx, text_look_phone_state *state, bool *open_paren) {
    uint8_t sep = 0u;
    if (!text_look_take_sep_byte(ctx, state, &sep)) return false;
    if (state->cur < ctx->valid_len && ctx->bytes[state->cur] == '(') {
        *open_paren = true;
        state->has_paren = 1u;
        state->cur += 1u;
    }
    if (sep != 0u && state->groups > 0u && state->groups <= 4u) state->seps[state->groups - 1u] = sep;
    return sep != 0u || *open_paren;
}

static bool text_look_phone_step(text_look_ctx *ctx, text_look_phone_state *state) {
    bool open_paren = false;
    if (state->digits > 0u && !text_look_phone_sep(ctx, state, &open_paren)) return false;
    if (text_look_phone_group(ctx, state) == 0u) return false;
    if (open_paren && (state->cur >= ctx->valid_len || ctx->bytes[state->cur] != ')')) return false;
    if (open_paren) state->cur += 1u;
    state->end = state->cur;
    return state->digits <= TEXT_LOOK_PHONE_MAX;
}

static bool text_look_phone_is_date(const text_look_phone_state *state) {
    if (state->groups != 3u || state->seps[0] != state->seps[1] || state->seps[0] == ' ') return false;
    if (state->group_lens[0] != 2u || state->group_lens[1] != 2u || state->group_lens[2] != 4u) return false;
    return text_look_in_range(state->group_vals[0], 1u, 31u) &&
           text_look_in_range(state->group_vals[1], 1u, 12u) &&
           text_look_in_range(state->group_vals[2], 1900u, 2199u);
}

static bool text_look_four_pairs(const text_look_phone_state *state) {
    for (size_t idx = 0u; idx < 4u; idx++) {
        if (state->group_lens[idx] != 2u) return false;
    }
    return true;
}

static bool text_look_phone_is_time(const text_look_phone_state *state) {
    if (state->groups != 4u || !text_look_four_pairs(state)) return false;
    if (state->seps[0] != '.' || state->seps[2] != '.' || state->seps[1] == '.') return false;
    return state->group_vals[0] <= 24u && state->group_vals[1] <= 59u &&
           state->group_vals[2] <= 24u && state->group_vals[3] <= 59u;
}

static bool text_look_phone_excluded(text_look_ctx *ctx, const text_look_phone_state *state) {
    text_rules_answer ans = {0};
    size_t tail = ctx->valid_len - state->pos;
    if (state->has_plus != 0u) return false;
    if (state->has_paren == 0u && (text_look_phone_is_date(state) || text_look_phone_is_time(state))) return true;
    if (state->digits > 9u) return false;
    if (tail > (state->end - state->pos) + 16u) tail = (state->end - state->pos) + 16u;
    text_rules_scan_prices((text_rules_span){ctx->bytes + state->pos, tail}, &ans);
    ctx->out->looks += ans.steps;
    return ans.allowed == 0u && ans.reason == TEXT_RULES_REFUSE_PRICE && ans.match_offset == 0u;
}

bool text_look_match_phone(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    text_look_phone_state state = {.pos = pos, .cur = pos};
    if (!text_look_phone_lead_ok(ctx, pos)) return false;
    if (ctx->bytes[pos] == '+') {
        state.has_plus = 1u;
        state.cur += 1u;
    }
    while (text_look_phone_step(ctx, &state)) {
    }
    if (state.digits > TEXT_LOOK_PHONE_MAX) {
        ctx->phone_skip_end = state.cur;
        return false;
    }
    if (state.digits < TEXT_LOOK_PHONE_MIN || !text_look_word_end(ctx->bytes, ctx->valid_len, state.end)) return false;
    if (text_look_phone_excluded(ctx, &state)) return false;
    *out_end = state.end;
    return true;
}
