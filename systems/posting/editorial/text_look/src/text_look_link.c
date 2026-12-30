#include "systems/posting/editorial/text_look/src/text_look_internal.h"

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

typedef enum text_look_script {
    TEXT_LOOK_SCRIPT_NONE = 0,
    TEXT_LOOK_SCRIPT_LATIN = 1,
    TEXT_LOOK_SCRIPT_OTHER = 2
} text_look_script;

static const char TEXT_LOOK_HTTPS[] = "https://";
static const char TEXT_LOOK_HTTP[] = "http://";
static const char TEXT_LOOK_WWW[] = "www.";
enum { TEXT_LOOK_WWW_BYTES = sizeof TEXT_LOOK_WWW - 1u, TEXT_LOOK_DOTTED_HOST_MIN = sizeof "a.b" - 1u };

static bool text_look_is_trail_punct(uint8_t byte) {
    static const char punct[] = ".,;:!?)";
    return memchr(punct, byte, sizeof punct - 1u) != NULL;
}

static bool text_look_prefix_ci(const uint8_t *bytes, size_t len, size_t pos, const char *lit) {
    size_t lit_len = strlen(lit);
    if (pos > len || lit_len > len - pos) return false;
    for (size_t idx = 0u; idx < lit_len; idx++) {
        uint8_t want = 0u;
        memcpy(&want, lit + idx, 1u);
        if (text_look_ascii_lower(bytes[pos + idx]) != want) return false;
    }
    return true;
}

static size_t text_look_scan_url_tail(text_look_ctx *ctx, size_t start) {
    size_t cur = start;
    while (cur < ctx->valid_len) {
        uint32_t point = 0u;
        size_t width = text_look_decode(ctx->bytes, ctx->valid_len, cur, &point);
        ctx->out->looks += 1u;
        if (width == 0u || point == '\n' || point == '\r') break;
        if (text_look_is_horiz_space(ctx->bytes + cur, width, point)) break;
        if (text_look_is_unseen(ctx->bytes, ctx->valid_len, cur, width)) break;
        cur += width;
    }
    return cur;
}

static size_t text_look_trim_url_end(const uint8_t *bytes, size_t min_end, size_t end) {
    while (end > min_end && text_look_is_trail_punct(bytes[end - 1u])) end -= 1u;
    return end;
}

bool text_look_label_ok(const uint8_t *bytes, size_t start, size_t end) {
    return end > start && bytes[start] != '-' && bytes[end - 1u] != '-';
}

static size_t text_look_host_width(const uint8_t *bytes, size_t len, size_t pos) {
    uint32_t point = 0u;
    size_t width = 0u;
    if (pos >= len) return 0u;
    if (bytes[pos] != '.' && (text_look_is_dom_char(bytes[pos]) || bytes[pos] == '_')) return 1u;
    width = text_look_decode(bytes, len, pos, &point);
    return width > 1u && text_rules_is_word_cp(point) ? width : 0u;
}

static size_t text_look_script_cut(const uint8_t *bytes, size_t start, size_t end) {
    text_look_script script = TEXT_LOOK_SCRIPT_NONE;
    for (size_t cur = start; cur < end; cur++) {
        text_look_script here = TEXT_LOOK_SCRIPT_NONE;
        if (text_look_is_ascii_alpha(bytes[cur])) here = TEXT_LOOK_SCRIPT_LATIN;
        else if (bytes[cur] >= UTF8_TWO_BYTE_LEAD) here = TEXT_LOOK_SCRIPT_OTHER;
        if (here == TEXT_LOOK_SCRIPT_NONE) continue;
        if (script != TEXT_LOOK_SCRIPT_NONE && here != script) return cur;
        script = here;
    }
    return end;
}

size_t text_look_letters(const uint8_t *bytes, size_t start, size_t end) {
    size_t count = 0u;
    size_t cur = start;
    while (cur < end) {
        uint32_t point = 0u;
        size_t width = text_look_decode(bytes, end, cur, &point);
        if (width == 0u || (width == 1u && !text_look_is_ascii_alpha(bytes[cur]))) return 0u;
        cur += width;
        count += 1u;
    }
    return count;
}

size_t text_look_scan_domain(text_look_ctx *ctx, size_t pos, size_t *last_start, uint32_t *dots) {
    size_t cur = pos;
    size_t label_start = pos;
    while (cur < ctx->valid_len) {
        size_t width = text_look_host_width(ctx->bytes, ctx->valid_len, cur);
        ctx->out->looks += 1u;
        if (ctx->bytes[cur] == '.') {
            if (text_look_host_width(ctx->bytes, ctx->valid_len, cur + 1u) == 0u) break;
            if (!text_look_label_ok(ctx->bytes, label_start, cur)) return 0u;
            *dots += 1u;
            label_start = cur + 1u;
            width = 1u;
        }
        if (width == 0u) break;
        cur += width;
    }
    *last_start = label_start;
    return *dots == 0u ? cur : text_look_script_cut(ctx->bytes, label_start, cur);
}

bool text_look_match_scheme(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    size_t scheme_len = 0u;
    size_t end = 0u;
    if (text_look_prefix_ci(ctx->bytes, ctx->valid_len, pos, TEXT_LOOK_HTTPS)) scheme_len = sizeof TEXT_LOOK_HTTPS - 1u;
    else if (text_look_prefix_ci(ctx->bytes, ctx->valid_len, pos, TEXT_LOOK_HTTP)) scheme_len = sizeof TEXT_LOOK_HTTP - 1u;
    else return false;
    end = text_look_trim_url_end(ctx->bytes, pos + scheme_len, text_look_scan_url_tail(ctx, pos + scheme_len));
    if (end <= pos + scheme_len) return false;
    *out_end = end;
    return true;
}

static bool text_look_is_path_start(uint8_t byte) {
    return byte == '/' || byte == '?' || byte == '#';
}

static bool text_look_has_inner_dot(const uint8_t *bytes, size_t start, size_t end) {
    size_t host_end = start;
    while (host_end < end && !text_look_is_path_start(bytes[host_end])) host_end += 1u;
    if (host_end < start + TEXT_LOOK_DOTTED_HOST_MIN || bytes[start] == '.') return false;
    for (size_t idx = start + 1u; idx + 1u < host_end; idx++) {
        if (bytes[idx] == '.' && bytes[idx - 1u] != '.' && bytes[idx + 1u] != '.') return true;
    }
    return false;
}

static bool text_look_same_word(const uint8_t *bytes, size_t start, size_t end, const char *lit) {
    text_rules_span want = {(const uint8_t *)lit, strlen(lit)};
    size_t cur = start;
    size_t at_lit = 0u;
    while (cur < end && at_lit < want.length) {
        uint32_t text_cp = 0u;
        uint32_t lit_cp = 0u;
        size_t text_w = text_look_decode(bytes, end, cur, &text_cp);
        size_t lit_w = text_rules_utf8_next(want, at_lit, &lit_cp);
        if (text_w == 0u || lit_w == 0u || text_rules_fold_cp(text_cp) != lit_cp) return false;
        cur += text_w;
        at_lit += lit_w;
    }
    return cur == end && at_lit == want.length;
}

static bool text_look_is_tld(const uint8_t *bytes, size_t start, size_t end) {
    static const char *const tlds[] = {"com", "org", "net", "bg", "eu", "de", "me", "link", "club", "events",
                                       "info", "io", "app", "co.uk", "\xD0\xB1\xD0\xB3"};
    for (size_t idx = 0u; idx < sizeof tlds / sizeof tlds[0]; idx++) {
        size_t len = strlen(tlds[idx]);
        if (end - start <= len || bytes[end - len - 1u] != '.') continue;
        if (text_look_same_word(bytes, end - len, end, tlds[idx])) return true;
    }
    return false;
}

static bool text_look_is_capital(const uint8_t *bytes, size_t len, size_t pos) {
    uint32_t point = 0u;
    return text_look_decode(bytes, len, pos, &point) != 0u && text_rules_fold_cp(point) != point;
}

static bool text_look_is_small(const uint8_t *bytes, size_t len, size_t pos) {
    uint32_t point = 0u;
    if (text_look_decode(bytes, len, pos, &point) == 0u || text_rules_fold_cp(point) != point) return false;
    return text_rules_is_word_cp(point) && !(point >= '0' && point <= '9') && point != '_';
}

static bool text_look_two_sentences(const uint8_t *bytes, size_t label_start, size_t end) {
    size_t dot = label_start - 1u;
    size_t back = text_look_prev_width(bytes, dot);
    size_t second = 0u;
    uint32_t point = 0u;
    if (back == 0u || !text_look_is_small(bytes, dot, dot - back)) return false;
    second = label_start + text_look_decode(bytes, end, label_start, &point);
    return text_look_is_capital(bytes, end, label_start) && text_look_is_small(bytes, end, second);
}

static bool text_look_starts_tail(uint8_t byte) {
    return byte == '/' || byte == '?' || byte == '#';
}

static size_t text_look_finish_bare(text_look_ctx *ctx, size_t pos, size_t label_start, size_t dom_end) {
    uint8_t next = dom_end < ctx->valid_len ? ctx->bytes[dom_end] : 0u;
    if (next != '/' || text_look_letters(ctx->bytes, label_start, dom_end) < TEXT_LOOK_LAST_LABEL_LETTERS_MIN) {
        if (!text_look_is_tld(ctx->bytes, pos, dom_end) || next == '@') return 0u;
    }
    if (text_look_starts_tail(next)) {
        return text_look_trim_url_end(ctx->bytes, dom_end, text_look_scan_url_tail(ctx, dom_end));
    }
    return text_look_two_sentences(ctx->bytes, label_start, dom_end) ? 0u : dom_end;
}

static bool text_look_match_www(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    size_t end = 0u;
    if (!text_look_prefix_ci(ctx->bytes, ctx->valid_len, pos, TEXT_LOOK_WWW)) return false;
    if (!text_look_word_start(ctx->bytes, pos) || text_look_bad_prev(ctx->bytes, pos)) return false;
    end = text_look_trim_url_end(ctx->bytes, pos + TEXT_LOOK_WWW_BYTES, text_look_scan_url_tail(ctx, pos + TEXT_LOOK_WWW_BYTES));
    if (!text_look_has_inner_dot(ctx->bytes, pos + TEXT_LOOK_WWW_BYTES, end)) return false;
    *out_end = end;
    return true;
}

static bool text_look_match_bare(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    size_t label_start = pos;
    uint32_t dots = 0u;
    size_t dom_end = 0u;
    size_t final_end = 0u;
    if (pos < ctx->domain_skip_end || !text_look_word_start(ctx->bytes, pos)) return false;
    if (text_look_bad_prev(ctx->bytes, pos)) return false;
    dom_end = text_look_scan_domain(ctx, pos, &label_start, &dots);
    if (dom_end == 0u || dots == 0u) return false;
    if (text_look_label_ok(ctx->bytes, label_start, dom_end)) {
        final_end = text_look_finish_bare(ctx, pos, label_start, dom_end);
    }
    if (final_end == 0u) {
        ctx->domain_skip_end = dom_end;
        return false;
    }
    *out_end = final_end;
    return true;
}

bool text_look_match_www_or_bare(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    if (text_look_match_www(ctx, pos, out_end)) return true;
    return text_look_match_bare(ctx, pos, out_end);
}
