#include "systems/posting/editorial/text_look/src/text_look_internal.h"

#include <string.h>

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

size_t text_look_scan_domain(text_look_ctx *ctx, size_t pos, size_t *last_start, uint32_t *dots) {
    size_t cur = pos;
    size_t label_start = pos;
    while (cur < ctx->valid_len && text_look_is_dom_char(ctx->bytes[cur])) {
        ctx->out->looks += 1u;
        if (ctx->bytes[cur] == '.') {
            if (cur + 1u >= ctx->valid_len || !text_look_is_dom_char(ctx->bytes[cur + 1u])) break;
            if (ctx->bytes[cur + 1u] == '.') break;
            if (!text_look_label_ok(ctx->bytes, label_start, cur)) return 0u;
            *dots += 1u;
            label_start = cur + 1u;
        }
        cur += 1u;
    }
    *last_start = label_start;
    return cur;
}

bool text_look_match_scheme(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    size_t scheme_len = 0u;
    size_t end = 0u;
    if (text_look_prefix_ci(ctx->bytes, ctx->valid_len, pos, "https://")) scheme_len = 8u;
    else if (text_look_prefix_ci(ctx->bytes, ctx->valid_len, pos, "http://")) scheme_len = 7u;
    else return false;
    if (!text_look_word_start(ctx->bytes, pos)) return false;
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
    if (host_end < start + 3u || bytes[start] == '.') return false;
    for (size_t idx = start + 1u; idx + 1u < host_end; idx++) {
        if (bytes[idx] == '.' && bytes[idx - 1u] != '.' && bytes[idx + 1u] != '.') return true;
    }
    return false;
}

static bool text_look_is_tld(const uint8_t *bytes, size_t start, size_t end) {
    static const char *const tlds[] = {"com", "org", "net", "bg", "eu", "de", "me", "link"};
    size_t len = end - start;
    for (size_t idx = 0u; idx < sizeof tlds / sizeof tlds[0]; idx++) {
        if (strlen(tlds[idx]) == len && text_look_prefix_ci(bytes, end, start, tlds[idx])) return true;
    }
    return false;
}

static size_t text_look_finish_bare(text_look_ctx *ctx, size_t dom_end) {
    uint8_t next = dom_end < ctx->valid_len ? ctx->bytes[dom_end] : 0u;
    if (dom_end >= ctx->valid_len) return dom_end;
    if (next == '/' || next == '?' || next == '#') {
        return text_look_trim_url_end(ctx->bytes, dom_end, text_look_scan_url_tail(ctx, dom_end));
    }
    return next != '@' && text_look_word_end(ctx->bytes, ctx->valid_len, dom_end) ? dom_end : 0u;
}

static bool text_look_match_www(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    size_t end = 0u;
    if (!text_look_prefix_ci(ctx->bytes, ctx->valid_len, pos, "www.")) return false;
    if (!text_look_word_start(ctx->bytes, pos) || text_look_bad_prev(ctx->bytes, pos)) return false;
    end = text_look_trim_url_end(ctx->bytes, pos + 4u, text_look_scan_url_tail(ctx, pos + 4u));
    if (!text_look_has_inner_dot(ctx->bytes, pos + 4u, end)) return false;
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
    if (!text_look_label_ok(ctx->bytes, label_start, dom_end) || !text_look_is_tld(ctx->bytes, label_start, dom_end)) {
        ctx->domain_skip_end = dom_end;
        return false;
    }
    final_end = text_look_finish_bare(ctx, dom_end);
    if (final_end == 0u) return false;
    *out_end = final_end;
    return true;
}

bool text_look_match_www_or_bare(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    if (text_look_match_www(ctx, pos, out_end)) return true;
    return text_look_match_bare(ctx, pos, out_end);
}
