#include "systems/posting/editorial/text_look/src/text_look_internal.h"

#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

enum {
    TEXT_LOOK_PHONE_MIN = 8,
    TEXT_LOOK_PHONE_MAX = 14,
    TEXT_LOOK_PHONE_BARE_MIN = 11,
    TEXT_LOOK_PHONE_SPACED_DASH_GROUP_MIN = 3,
    TEXT_LOOK_PHONE_GROUPS_KEPT = 4,
    TEXT_LOOK_GROUP_DIGITS_READ = 4,
    TEXT_LOOK_GROUP_LEN_TOP = TEXT_LOOK_GROUP_DIGITS_READ + 1
};

enum { TEXT_LOOK_HYPHEN = 0x2010, TEXT_LOOK_MINUS_SIGN = 0x2212 };

enum {
    TEXT_LOOK_DAY_GROUP = 0,
    TEXT_LOOK_MONTH_GROUP = 1,
    TEXT_LOOK_YEAR_GROUP = 2,
    TEXT_LOOK_DATE_GROUPS = 3,
    TEXT_LOOK_DAY_DIGITS = 2,
    TEXT_LOOK_MONTH_DIGITS = 2,
    TEXT_LOOK_YEAR_DIGITS = 4,
    TEXT_LOOK_DAY_LAST = 31,
    TEXT_LOOK_MONTH_LAST = 12,
    TEXT_LOOK_YEAR_FIRST = 1900,
    TEXT_LOOK_YEAR_LAST = 2199
};

enum {
    TEXT_LOOK_FROM_GROUP = 0,
    TEXT_LOOK_FROM_MINUTE_GROUP = 1,
    TEXT_LOOK_TO_GROUP = 2,
    TEXT_LOOK_TO_MINUTE_GROUP = 3,
    TEXT_LOOK_PERIOD_GROUPS = 4,
    TEXT_LOOK_PERIOD_DIGITS = 2,
    TEXT_LOOK_MINUTE_LAST = 59
};

enum { TEXT_LOOK_PRICE_TAIL_MAX = 16, TEXT_LOOK_PRICE_DIGITS_MAX = 9 };

typedef struct text_look_phone_state {
    size_t pos;
    size_t cur;
    size_t end;
    size_t first_len;
    uint32_t digits;
    uint32_t groups;
    uint32_t group_lens[TEXT_LOOK_PHONE_GROUPS_KEPT];
    uint32_t group_vals[TEXT_LOOK_PHONE_GROUPS_KEPT];
    uint8_t seps[TEXT_LOOK_PHONE_GROUPS_KEPT];
    uint8_t has_plus;
    uint8_t has_paren;
    uint8_t reserved[2];
} text_look_phone_state;

static bool text_look_in_range(uint32_t value, uint32_t low, uint32_t high) {
    return value >= low && value <= high;
}

static bool text_look_byte_is(const text_look_ctx *ctx, size_t pos, uint8_t want) {
    return pos < ctx->valid_len && ctx->bytes[pos] == want;
}

static bool text_look_digit_at(const text_look_ctx *ctx, size_t pos) {
    return pos < ctx->valid_len && text_look_is_ascii_digit(ctx->bytes[pos]);
}

static size_t text_look_sep_sign(const text_look_ctx *ctx, size_t cur, uint8_t *sep) {
    uint32_t point = 0u;
    size_t width = 0u;
    if (cur >= ctx->valid_len) return 0u;
    width = text_look_decode(ctx->bytes, ctx->valid_len, cur, &point);
    if (width == 0u) return 0u;
    if (text_look_is_horiz_space(ctx->bytes + cur, width, point)) *sep = ' ';
    else if (point == '-' || text_look_in_range(point, TEXT_LOOK_HYPHEN, TEXT_LOOK_HORIZONTAL_BAR) || point == TEXT_LOOK_MINUS_SIGN) *sep = '-';
    else if (point == '.' || point == '/') *sep = ctx->bytes[cur];
    else return 0u;
    return width;
}

static size_t text_look_sep_run(const text_look_ctx *ctx, size_t cur, bool spaced_dash, uint8_t *sep) {
    uint8_t next = 0u;
    uint8_t last = 0u;
    size_t width = text_look_sep_sign(ctx, cur, sep);
    size_t more = 0u;
    if (width == 0u || *sep != ' ') return width;
    more = text_look_sep_sign(ctx, cur + width, &next);
    if (more == 0u) return width;
    if (next == ' ') return width + more;
    if (next != '-' || !spaced_dash) return width;
    *sep = '-';
    width += more;
    more = text_look_sep_sign(ctx, cur + width, &last);
    return last == ' ' ? width + more : width;
}

static uint32_t text_look_cap_group_len(uint32_t len) {
    return len < TEXT_LOOK_GROUP_LEN_TOP ? len : TEXT_LOOK_GROUP_LEN_TOP;
}

static void text_look_phone_note(text_look_phone_state *state, uint32_t len, uint32_t val) {
    if (state->groups == 0u) state->first_len = len;
    if (state->groups < TEXT_LOOK_PHONE_GROUPS_KEPT) {
        state->group_lens[state->groups] = text_look_cap_group_len(len);
        state->group_vals[state->groups] = val;
    }
    state->groups += 1u;
    state->digits += len;
}

static bool text_look_phone_group(text_look_ctx *ctx, text_look_phone_state *state) {
    uint32_t len = 0u;
    uint32_t val = 0u;
    while (text_look_digit_at(ctx, state->cur)) {
        ctx->out->looks += 1u;
        if (len < TEXT_LOOK_GROUP_DIGITS_READ) val = val * CORE_DECIMAL_BASE + (uint32_t)(ctx->bytes[state->cur] - '0');
        len += 1u;
        state->cur += 1u;
    }
    if (len == 0u) return false;
    if (state->digits + len > TEXT_LOOK_PHONE_MAX) {
        if (state->groups == 0u) ctx->phone_skip_end = state->cur;
        return false;
    }
    text_look_phone_note(state, len, val);
    return true;
}

static bool text_look_is_ddmm(const uint8_t *bytes, size_t len, size_t start, size_t dot_pos) {
    const size_t month = dot_pos + 1u;
    const size_t end = month + TEXT_LOOK_MONTH_DIGITS;
    if (dot_pos - start > TEXT_LOOK_DAY_DIGITS || end > len || bytes[dot_pos] != '.') return false;
    if (!text_look_is_ascii_digit(bytes[month]) || !text_look_is_ascii_digit(bytes[month + 1u])) return false;
    return end >= len || !text_look_is_dom_char(bytes[end]);
}

static bool text_look_next_is_time_or_price(text_look_ctx *ctx, size_t start) {
    size_t cur = start;
    size_t tail = ctx->valid_len - start;
    text_rules_answer ans = {0};
    while (text_look_digit_at(ctx, cur)) cur += 1u;
    ctx->out->looks += cur - start;
    if (cur == start) return false;
    if (text_look_byte_is(ctx, cur, ':')) return true;
    if (text_look_is_ddmm(ctx->bytes, ctx->valid_len, start, cur)) return true;
    if (tail > (cur - start) + TEXT_LOOK_PRICE_TAIL_MAX) tail = (cur - start) + TEXT_LOOK_PRICE_TAIL_MAX;
    text_rules_scan_prices((text_rules_span){ctx->bytes + start, tail}, &ans);
    ctx->out->looks += ans.steps;
    return ans.allowed == 0u && ans.reason == TEXT_RULES_REFUSE_PRICE && ans.match_offset == 0u;
}

static bool text_look_is_opener(const text_look_ctx *ctx, size_t cur) {
    return text_look_byte_is(ctx, cur, '+') || text_look_byte_is(ctx, cur, '(');
}

static bool text_look_space_before_time(text_look_ctx *ctx, size_t before, size_t cur, uint8_t sep) {
    return sep == ' ' && !text_look_digit_at(ctx, before) && text_look_digit_at(ctx, cur + 1u) &&
           text_look_next_is_time_or_price(ctx, cur);
}

static bool text_look_next_number(text_look_ctx *ctx, size_t cur) {
    uint32_t digits = 0u;
    uint8_t sep = 0u;
    if (!text_look_is_opener(ctx, cur) && !text_look_byte_is(ctx, cur, '0')) return false;
    while (text_look_is_opener(ctx, cur)) cur += 1u;
    while (digits < TEXT_LOOK_PHONE_MIN) {
        size_t width = 1u;
        ctx->out->looks += 1u;
        if (text_look_digit_at(ctx, cur)) digits += 1u;
        else if (!text_look_byte_is(ctx, cur, ')')) width = text_look_sep_run(ctx, cur, false, &sep);
        if (width == 0u) return false;
        cur += width;
        if (text_look_space_before_time(ctx, cur - width, cur, sep)) return false;
    }
    return true;
}

static bool text_look_phone_sep(text_look_ctx *ctx, text_look_phone_state *state) {
    uint8_t sep = 0u;
    size_t width = text_look_sep_run(ctx, state->cur, state->first_len >= TEXT_LOOK_PHONE_SPACED_DASH_GROUP_MIN, &sep);
    size_t next = state->cur + width;
    if (width == 0u) return ctx->bytes[state->cur - 1u] == ')' || text_look_byte_is(ctx, state->cur, '(');
    if (state->digits >= TEXT_LOOK_PHONE_MIN && (sep == ' ' || sep == '/')) {
        if (text_look_next_number(ctx, next)) return false;
        if (sep == ' ' && text_look_next_is_time_or_price(ctx, next)) return false;
    }
    if (state->groups <= TEXT_LOOK_PHONE_GROUPS_KEPT) state->seps[state->groups - 1u] = sep;
    state->cur = next;
    return true;
}

static bool text_look_phone_step(text_look_ctx *ctx, text_look_phone_state *state) {
    bool open_paren = false;
    if (state->digits > 0u && !text_look_phone_sep(ctx, state)) return false;
    if (text_look_byte_is(ctx, state->cur, '(')) {
        open_paren = true;
        state->has_paren = 1u;
        state->cur += 1u;
    }
    if (state->digits == 0u && text_look_byte_is(ctx, state->cur, '+')) {
        state->has_plus = 1u;
        state->cur += 1u;
    }
    if (!text_look_phone_group(ctx, state)) return false;
    if (open_paren && !text_look_byte_is(ctx, state->cur, ')')) return false;
    if (open_paren) state->cur += 1u;
    state->end = state->cur;
    return true;
}

static bool text_look_stands_before(const uint8_t *bytes, size_t pos, const char *sign) {
    const size_t length = strlen(sign);
    return pos >= length && memcmp(bytes + (pos - length), sign, length) == 0;
}

static bool text_look_prev_currency(const uint8_t *bytes, size_t pos) {
    return text_look_stands_before(bytes, pos, "$") || text_look_stands_before(bytes, pos, "\xC2\xA3") ||
           text_look_stands_before(bytes, pos, "\xE2\x82\xAC");
}

static bool text_look_joins_digits(uint8_t byte) {
    static const char joins[] = ".-/:,";
    return memchr(joins, byte, sizeof joins - 1u) != NULL;
}

static bool text_look_phone_prev_ok(const text_look_ctx *ctx, size_t pos) {
    uint8_t prev = 0u;
    size_t before = 0u;
    if (pos == 0u) return true;
    before = pos - 1u;
    prev = ctx->bytes[before];
    if (ctx->bytes[pos] == '+') return prev != '+';
    if (text_look_is_ascii_digit(prev)) return false;
    if (!text_look_joins_digits(prev)) return true;
    return before == 0u || before == ctx->phone_end || !text_look_is_ascii_digit(ctx->bytes[before - 1u]);
}

static bool text_look_phone_lead_ok(text_look_ctx *ctx, size_t pos) {
    size_t first = ctx->bytes[pos] == '(' ? pos + 1u : pos;
    if (pos < ctx->phone_skip_end) return false;
    if (!text_look_byte_is(ctx, first, '+') && !text_look_digit_at(ctx, first)) return false;
    return !text_look_prev_currency(ctx->bytes, pos) && text_look_phone_prev_ok(ctx, pos);
}

static bool text_look_phone_is_date(const text_look_phone_state *state) {
    const uint32_t *lens = state->group_lens;
    const uint32_t *vals = state->group_vals;
    if (state->groups != TEXT_LOOK_DATE_GROUPS) return false;
    if (state->seps[TEXT_LOOK_DAY_GROUP] != state->seps[TEXT_LOOK_MONTH_GROUP]) return false;
    if (lens[TEXT_LOOK_DAY_GROUP] != TEXT_LOOK_DAY_DIGITS || lens[TEXT_LOOK_MONTH_GROUP] != TEXT_LOOK_MONTH_DIGITS) return false;
    if (lens[TEXT_LOOK_YEAR_GROUP] != TEXT_LOOK_YEAR_DIGITS) return false;
    return text_look_in_range(vals[TEXT_LOOK_DAY_GROUP], 1u, TEXT_LOOK_DAY_LAST) &&
           text_look_in_range(vals[TEXT_LOOK_MONTH_GROUP], 1u, TEXT_LOOK_MONTH_LAST) &&
           text_look_in_range(vals[TEXT_LOOK_YEAR_GROUP], TEXT_LOOK_YEAR_FIRST, TEXT_LOOK_YEAR_LAST);
}

static bool text_look_four_pairs(const text_look_phone_state *state) {
    for (size_t idx = 0u; idx < TEXT_LOOK_PERIOD_GROUPS; idx++) {
        if (state->group_lens[idx] != TEXT_LOOK_PERIOD_DIGITS) return false;
    }
    return true;
}

static bool text_look_phone_is_time(const text_look_phone_state *state) {
    const uint8_t *seps = state->seps;
    const uint32_t *vals = state->group_vals;
    if (state->groups != TEXT_LOOK_PERIOD_GROUPS || !text_look_four_pairs(state)) return false;
    if (seps[TEXT_LOOK_FROM_GROUP] != '.' || seps[TEXT_LOOK_TO_GROUP] != '.' || seps[TEXT_LOOK_FROM_MINUTE_GROUP] == '.') return false;
    return vals[TEXT_LOOK_FROM_GROUP] <= TEXT_LOOK_DAY_LAST && vals[TEXT_LOOK_FROM_MINUTE_GROUP] <= TEXT_LOOK_MINUTE_LAST &&
           vals[TEXT_LOOK_TO_GROUP] <= TEXT_LOOK_DAY_LAST && vals[TEXT_LOOK_TO_MINUTE_GROUP] <= TEXT_LOOK_MINUTE_LAST;
}

static bool text_look_phone_is_price(text_look_ctx *ctx, const text_look_phone_state *state) {
    text_rules_answer ans = {0};
    size_t tail = ctx->valid_len - state->pos;
    if (tail > (state->end - state->pos) + TEXT_LOOK_PRICE_TAIL_MAX) tail = (state->end - state->pos) + TEXT_LOOK_PRICE_TAIL_MAX;
    text_rules_scan_prices((text_rules_span){ctx->bytes + state->pos, tail}, &ans);
    ctx->out->looks += ans.steps;
    return ans.allowed == 0u && ans.reason == TEXT_RULES_REFUSE_PRICE && ans.match_offset == 0u;
}

static bool text_look_phone_excluded(text_look_ctx *ctx, const text_look_phone_state *state) {
    if (state->has_plus != 0u) return false;
    if (state->group_lens[0] == 1u && state->seps[0] == '.') return true;
    if (state->has_paren == 0u && (text_look_phone_is_date(state) || text_look_phone_is_time(state))) return true;
    return state->digits <= TEXT_LOOK_PRICE_DIGITS_MAX && text_look_phone_is_price(ctx, state);
}

static bool text_look_phone_first_ok(const text_look_ctx *ctx, const text_look_phone_state *state) {
    size_t first = ctx->bytes[state->pos] == '(' ? state->pos + 1u : state->pos;
    if (state->has_plus != 0u || ctx->bytes[first] == '0') return true;
    return state->first_len >= TEXT_LOOK_PHONE_BARE_MIN;
}

bool text_look_match_phone(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    text_look_phone_state state = {.pos = pos, .cur = pos};
    if (!text_look_phone_lead_ok(ctx, pos)) return false;
    if (!text_look_phone_step(ctx, &state) || !text_look_phone_first_ok(ctx, &state)) return false;
    while (text_look_phone_step(ctx, &state)) {
    }
    if (state.digits < TEXT_LOOK_PHONE_MIN || text_look_phone_excluded(ctx, &state)) return false;
    ctx->phone_end = state.end;
    *out_end = state.end;
    return true;
}
