#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/deskplan/address/deskaddress.h"
#include "lib/fmt/deskplan/names/desknames.h"
#include "lib/fmt/deskplan/src/deskplan_internal.h"

enum { QUOTES = sizeof "\"\"" - 1 };

bool deskplan_fail(deskplan_parser_t *parser, deskplan_rc reason, uint32_t col) {
    parser->err->reason = reason;
    parser->err->line = parser->line_num;
    parser->err->column = col;
    return false;
}

bool deskplan_store_u8(uint32_t val, uint8_t *out) {
    if (val > UINT8_MAX) {
        return false;
    }
    uint8_t acc = 0;
    for (uint32_t step = 0; step < val; step++) {
        acc++;
    }
    *out = acc;
    return true;
}

bool deskplan_store_u16(uint32_t val, uint16_t *out) {
    if (val > UINT16_MAX) {
        return false;
    }
    uint16_t acc = 0;
    for (uint32_t step = 0; step < val; step++) {
        acc++;
    }
    *out = acc;
    return true;
}

bool deskplan_span_eq(deskplan_span_t span, const char *lit) {
    size_t lit_len = strlen(lit);
    if (span.len != lit_len) {
        return false;
    }
    if (lit_len == 0) {
        return true;
    }
    return span.ptr != NULL && memcmp(span.ptr, lit, lit_len) == 0;
}

static bool deskplan_advance_span(deskplan_span_t *rest, uint32_t pos) {
    if (pos == rest->len) {
        rest->ptr = NULL;
        rest->len = 0;
        rest->col += pos;
        return true;
    }
    rest->ptr += pos + 1u;
    rest->len -= pos + 1u;
    rest->col += pos + 1u;
    return rest->len > 0 && rest->ptr[0] != ' ';
}

bool deskplan_take_token(deskplan_span_t *rest, deskplan_span_t *out) {
    uint32_t pos = 0;
    if (rest->len == 0 || rest->ptr == NULL || rest->ptr[0] == ' ') {
        return false;
    }
    while (pos < rest->len && rest->ptr[pos] != ' ') {
        pos++;
    }
    out->ptr = rest->ptr;
    out->len = pos;
    out->col = rest->col;
    return deskplan_advance_span(rest, pos);
}

bool deskplan_take_exact(deskplan_parser_t *parser, deskplan_span_t *rest, deskplan_span_t *toks, size_t count) {
    for (size_t idx = 0; idx < count; idx++) {
        if (!deskplan_take_token(rest, &toks[idx])) {
            return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest->col);
        }
    }
    return true;
}

static bool deskplan_is_lower(unsigned char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool deskplan_is_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

bool deskplan_is_ident_chars(deskplan_span_t span) {
    if (span.len == 0 || span.ptr == NULL || !deskplan_is_lower((unsigned char)span.ptr[0])) {
        return false;
    }
    for (uint32_t idx = 1; idx < span.len; idx++) {
        unsigned char byte = (unsigned char)span.ptr[idx];
        if (!deskplan_is_lower(byte) && !deskplan_is_digit(byte) && byte != '_') {
            return false;
        }
    }
    return true;
}

bool deskplan_parse_name(deskplan_parser_t *parser, deskplan_span_t span, char dst[DESKPLAN_NAME_CAP], uint8_t *len_out) {
    if (!deskplan_is_ident_chars(span)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, span.col);
    }
    if (span.len < DESKPLAN_NAME_MIN || span.len > DESKPLAN_NAME_MAX || !deskplan_store_u8(span.len, len_out)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, span.col);
    }
    memcpy(dst, span.ptr, span.len);
    dst[span.len] = '\0';
    return true;
}

static bool deskplan_step_digit(unsigned char byte, uint32_t limit, uint32_t *acc) {
    if (!deskplan_is_digit(byte)) {
        return false;
    }
    uint32_t digit = (uint32_t)(byte - '0');
    if (digit > limit || *acc > (limit - digit) / CORE_DECIMAL_BASE) {
        return false;
    }
    *acc = *acc * CORE_DECIMAL_BASE + digit;
    return true;
}

static bool deskplan_read_decimal(deskplan_span_t span, uint32_t limit, uint32_t *out) {
    uint32_t acc = 0;
    if (span.len == 0 || span.ptr == NULL || (span.len > 1 && span.ptr[0] == '0')) {
        return false;
    }
    for (uint32_t idx = 0; idx < span.len; idx++) {
        if (!deskplan_step_digit((unsigned char)span.ptr[idx], limit, &acc)) {
            return false;
        }
    }
    *out = acc;
    return true;
}

bool deskplan_parse_uint(deskplan_parser_t *parser, deskplan_span_t span, uint32_t limit, uint32_t *out) {
    if (!deskplan_read_decimal(span, limit, out)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, span.col);
    }
    return true;
}

bool deskplan_parse_wait(deskplan_parser_t *parser, deskplan_span_t span, uint32_t *out) {
    uint32_t val = 0;
    if (!deskplan_parse_uint(parser, span, UINT32_MAX, &val)) {
        return false;
    }
    if (val > DESKPLAN_WAIT_MAX) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, span.col);
    }
    *out = val;
    return deskplan_add_wait(parser, val, span.col);
}

static bool deskplan_fail_at(deskplan_parser_t *parser, deskplan_rc reason, deskplan_span_t span, size_t offset) {
    uint32_t col = span.col;
    for (size_t step = 0; step < offset; step++) {
        col++;
    }
    return deskplan_fail(parser, reason, col);
}

bool deskplan_parse_host(deskplan_parser_t *parser, deskplan_span_t span, bool allow_wild, deskplan_host_t *out) {
    core_str_t host = {span.ptr, span.len};
    size_t bad_at = 0;
    deskaddress_verdict verdict = allow_wild ? deskaddress_host_pattern(host, &bad_at) : deskaddress_host(host, &bad_at);
    if (verdict == DESKADDRESS_BAD_WILDCARD) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_WILDCARD, span.col);
    }
    if (verdict != DESKADDRESS_GOOD || !deskplan_store_u8(span.len, &out->len)) {
        return deskplan_fail_at(parser, DESKPLAN_REFUSED_HOST, span, bad_at);
    }
    memcpy(out->pattern, span.ptr, span.len);
    out->pattern[span.len] = '\0';
    out->wildcard = deskaddress_is_wildcard(host) ? 1u : 0u;
    return true;
}

bool deskplan_check_path(deskplan_parser_t *parser, deskplan_span_t span, deskplan_rc bad_rc) {
    size_t bad_at = 0;
    if (span.len > DESKPLAN_PATH_MAX) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, span.col);
    }
    if (!deskaddress_path((core_str_t){span.ptr, span.len}, &bad_at)) {
        return deskplan_fail_at(parser, bad_rc, span, bad_at);
    }
    return true;
}

bool deskplan_unquote(deskplan_parser_t *parser, deskplan_span_t span, deskplan_span_t *inner) {
    if (span.len < QUOTES || span.ptr == NULL || span.ptr[0] != '"' || span.ptr[span.len - 1u] != '"') {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, span.col);
    }
    *inner = (deskplan_span_t){span.ptr + 1u, span.len - QUOTES, span.col + 1u};
    return true;
}

bool deskplan_parse_quoted(deskplan_parser_t *parser, deskplan_span_t span, char dst[DESKPLAN_TEXT_CAP], uint8_t *len_out) {
    deskplan_span_t inner = {NULL, 0, 0};
    size_t bad_at = 0;
    if (!deskplan_unquote(parser, span, &inner)) {
        return false;
    }
    if (inner.len < DESKPLAN_TEXT_MIN || inner.len > DESKPLAN_TEXT_MAX || !deskplan_store_u8(inner.len, len_out)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, inner.col);
    }
    if (!desknames_valid((core_str_t){inner.ptr, inner.len}, &bad_at)) {
        return deskplan_fail_at(parser, DESKPLAN_REFUSED_TEXT, inner, bad_at);
    }
    memcpy(dst, inner.ptr, inner.len);
    dst[inner.len] = '\0';
    return true;
}
