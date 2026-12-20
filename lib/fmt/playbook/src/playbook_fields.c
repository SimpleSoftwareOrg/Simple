#include <string.h>

#include "lib/fmt/playbook/src/playbook_internal.h"

static const char hex_chars[] = "0123456789abcdef";

bool playbook_fail(playbook_parser_t *parser, playbook_rc reason, uint32_t col) {
    parser->err->reason = reason;
    parser->err->line = parser->line_num;
    parser->err->column = col;
    return false;
}

bool playbook_store_u8(uint32_t val, uint8_t *out) {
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

bool playbook_store_u16(uint32_t val, uint16_t *out) {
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

bool playbook_span_eq(playbook_span_t span, const char *lit) {
    size_t lit_len = strlen(lit);
    if (span.len != lit_len) {
        return false;
    }
    if (lit_len == 0) {
        return true;
    }
    return span.ptr != NULL && memcmp(span.ptr, lit, lit_len) == 0;
}

static bool advance_span(playbook_span_t *rest, uint32_t pos) {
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

bool playbook_span_take(playbook_span_t *rest, playbook_span_t *out) {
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
    return advance_span(rest, pos);
}

static bool is_lower(unsigned char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool is_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

bool playbook_is_ident_chars(playbook_span_t span) {
    if (span.len == 0 || span.ptr == NULL || !is_lower((unsigned char)span.ptr[0])) {
        return false;
    }
    for (uint32_t idx = 1; idx < span.len; idx++) {
        unsigned char byte = (unsigned char)span.ptr[idx];
        if (!is_lower(byte) && !is_digit(byte) && byte != '_') {
            return false;
        }
    }
    return true;
}

bool playbook_parse_name(playbook_parser_t *parser, playbook_span_t span, char dst[PLAYBOOK_NAME_CAP], uint8_t *len_out) {
    if (!playbook_is_ident_chars(span)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, span.col);
    }
    if (span.len < PLAYBOOK_NAME_MIN || span.len > PLAYBOOK_NAME_MAX || !playbook_store_u8(span.len, len_out)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, span.col);
    }
    memcpy(dst, span.ptr, span.len);
    dst[span.len] = '\0';
    return true;
}

static bool step_digit(unsigned char byte, uint32_t limit, uint32_t *acc) {
    if (!is_digit(byte)) {
        return false;
    }
    uint32_t digit = (uint32_t)(byte - '0');
    if (digit > limit || *acc > (limit - digit) / 10u) {
        return false;
    }
    *acc = *acc * 10u + digit;
    return true;
}

static bool read_decimal(playbook_span_t span, uint32_t limit, uint32_t *out) {
    uint32_t acc = 0;
    if (span.len == 0 || span.ptr == NULL || (span.len > 1 && span.ptr[0] == '0')) {
        return false;
    }
    for (uint32_t idx = 0; idx < span.len; idx++) {
        if (!step_digit((unsigned char)span.ptr[idx], limit, &acc)) {
            return false;
        }
    }
    *out = acc;
    return true;
}

bool playbook_parse_uint(playbook_parser_t *parser, playbook_span_t span, uint32_t limit, uint32_t *out) {
    if (!read_decimal(span, limit, out)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, span.col);
    }
    return true;
}

static bool advance_csv(playbook_span_t *rest, uint32_t pos) {
    if (pos == rest->len) {
        rest->ptr = NULL;
        rest->len = 0;
        rest->col += pos;
        return pos > 0;
    }
    rest->ptr += pos + 1u;
    rest->len -= pos + 1u;
    rest->col += pos + 1u;
    return pos > 0 && rest->len > 0;
}

static bool take_csv_part(playbook_span_t *rest, char sep, playbook_span_t *part) {
    uint32_t pos = 0;
    if (rest->len == 0 || rest->ptr == NULL) {
        return false;
    }
    while (pos < rest->len && rest->ptr[pos] != sep) {
        pos++;
    }
    part->ptr = rest->ptr;
    part->len = pos;
    part->col = rest->col;
    return advance_csv(rest, pos);
}

static bool rect_in_frame(const uint32_t vals[4]) {
    if (vals[2] == 0 || vals[3] == 0) {
        return false;
    }
    return vals[0] <= PLAYBOOK_FRAME_W - vals[2] && vals[1] <= PLAYBOOK_FRAME_H - vals[3];
}

static bool store_rect(const uint32_t vals[4], playbook_rect_t *out) {
    return playbook_store_u16(vals[0], &out->pos_x) && playbook_store_u16(vals[1], &out->pos_y) &&
           playbook_store_u16(vals[2], &out->width) && playbook_store_u16(vals[3], &out->height);
}

bool playbook_parse_rect(playbook_parser_t *parser, playbook_span_t span, playbook_rect_t *out) {
    playbook_span_t rest = span;
    playbook_span_t part = {NULL, 0, 0};
    uint32_t vals[4] = {0, 0, 0, 0};
    for (uint32_t idx = 0; idx < 4; idx++) {
        uint32_t lim = (idx == 0 || idx == 2) ? PLAYBOOK_FRAME_W : PLAYBOOK_FRAME_H;
        if (!take_csv_part(&rest, ',', &part) || !read_decimal(part, lim, &vals[idx])) {
            return playbook_fail(parser, PLAYBOOK_REFUSED_RECT, part.ptr != NULL ? part.col : span.col);
        }
    }
    if (rest.len != 0 || !rect_in_frame(vals)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_RECT, span.col);
    }
    return store_rect(vals, out);
}

static bool hex_nibble(unsigned char byte, uint8_t *out) {
    for (uint8_t idx = 0; idx < 16u; idx++) {
        if ((unsigned char)hex_chars[idx] == byte) {
            *out = idx;
            return true;
        }
    }
    return false;
}

bool playbook_parse_hex(playbook_parser_t *parser, playbook_span_t span, uint8_t out[PLAYBOOK_HASH_BYTES]) {
    if (span.len != PLAYBOOK_HEX_LEN || span.ptr == NULL) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_HASH, span.col);
    }
    for (uint32_t idx = 0; idx < PLAYBOOK_HASH_BYTES; idx++) {
        uint8_t high = 0;
        uint8_t low = 0;
        if (!hex_nibble((unsigned char)span.ptr[idx * 2u], &high) ||
            !hex_nibble((unsigned char)span.ptr[idx * 2u + 1u], &low)) {
            return playbook_fail(parser, PLAYBOOK_REFUSED_HASH, span.col + idx * 2u);
        }
        uint32_t packed = ((uint32_t)high << 4) | (uint32_t)low;
        if (!playbook_store_u8(packed, &out[idx])) {
            return playbook_fail(parser, PLAYBOOK_REFUSED_HASH, span.col + idx * 2u);
        }
    }
    return true;
}

static bool check_host_label(playbook_span_t label, bool *all_digits) {
    bool digits = true;
    if (label.len == 0 || label.len > PLAYBOOK_HOST_LABEL_MAX) {
        return false;
    }
    if (label.ptr[0] == '-' || label.ptr[label.len - 1u] == '-') {
        return false;
    }
    for (uint32_t idx = 0; idx < label.len; idx++) {
        unsigned char byte = (unsigned char)label.ptr[idx];
        if (!is_lower(byte) && !is_digit(byte) && byte != '-') {
            return false;
        }
        digits = digits && is_digit(byte);
    }
    *all_digits = digits;
    return true;
}

bool playbook_parse_host(playbook_parser_t *parser, playbook_span_t span, playbook_host_t *out) {
    playbook_span_t rest = span;
    playbook_span_t label = {NULL, 0, 0};
    bool last_digits = true;
    if (span.len < PLAYBOOK_HOST_MIN || span.len > PLAYBOOK_HOST_MAX || span.ptr == NULL) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_HOST, span.col);
    }
    while (rest.len > 0) {
        if (!take_csv_part(&rest, '.', &label) || !check_host_label(label, &last_digits)) {
            return playbook_fail(parser, PLAYBOOK_REFUSED_HOST, label.ptr != NULL ? label.col : span.col);
        }
    }
    if (last_digits || !playbook_store_u8(span.len, &out->len)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_HOST, span.col);
    }
    memcpy(out->name, span.ptr, span.len);
    out->name[span.len] = '\0';
    return true;
}
