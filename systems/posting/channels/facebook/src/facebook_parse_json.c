#include "systems/posting/channels/facebook/src/facebook_parse_priv.h"

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"

static bool key_equals(core_str_t key, const char *word) {
    size_t word_len = strlen(word);
    return key.len == word_len && memcmp(key.ptr, word, word_len) == 0;
}

bool facebook_pull_open(facebook_parse_work *work, core_str_t body) {
    jpull_limits_t limits = jpull_limits_default();
    if (body.ptr == NULL && body.len > 0) return false;
    limits.skip_overlong = true;
    limits.max_depth = 16;
    if (!jpull_init(&work->pull, work->scratch, sizeof work->scratch, &limits)) return false;
    return jpull_feed(&work->pull, body, true);
}

static bool token_stops(jpull_kind_t kind) {
    return kind == JP_ERROR || kind == JP_END || kind == JP_NEED_MORE;
}

bool facebook_pull_skip_value(jpull_t *pull, jpull_tok_t *first) {
    uint32_t depth = 0;
    jpull_tok_t tok = *first;
    for (;;) {
        if (token_stops(tok.kind)) return false;
        if (tok.kind == JP_BEGIN_OBJ || tok.kind == JP_BEGIN_ARR) depth += 1u;
        else if (tok.kind == JP_END_OBJ || tok.kind == JP_END_ARR) {
            if (depth == 0u) return false;
            depth -= 1u;
        }
        if (depth == 0u) return true;
        (void)jpull_next(pull, &tok);
    }
}

bool facebook_pull_read_u32(core_str_t text, uint32_t *result) {
    uint32_t value = 0;
    if (text.ptr == NULL || text.len == 0 || text.len > 10) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte_val = (unsigned char)text.ptr[index];
        uint32_t digit;
        if (byte_val < (unsigned char)'0' || byte_val > (unsigned char)'9') return false;
        digit = (uint32_t)(byte_val - (unsigned char)'0');
        if (value > (UINT32_MAX - digit) / 10u) return false;
        value = value * 10u + digit;
    }
    *result = value;
    return true;
}

void facebook_sanitize_msg(core_str_t src, char dst[FACEBOOK_ERROR_MSG_MAX_BYTES], uint16_t *out_len) {
    size_t cut = facebook_utf8_cut_len(src, FACEBOOK_ERROR_MSG_MAX_BYTES);
    uint16_t written = 0;
    for (size_t index = 0; index < cut; index++) {
        unsigned char byte_val = (unsigned char)src.ptr[index];
        if (byte_val < 0x20u || byte_val == 0x7Fu) dst[index] = ' ';
        else dst[index] = src.ptr[index];
        written += 1u;
    }
    *out_len = written;
}

static uint32_t hex_value(unsigned char digit, bool *valid) {
    if (digit >= (unsigned char)'0' && digit <= (unsigned char)'9') return (uint32_t)(digit - (unsigned char)'0');
    if (digit >= (unsigned char)'a' && digit <= (unsigned char)'f') return (uint32_t)(digit - (unsigned char)'a') + 10u;
    if (digit >= (unsigned char)'A' && digit <= (unsigned char)'F') return (uint32_t)(digit - (unsigned char)'A') + 10u;
    *valid = false;
    return 0u;
}

static bool parse_u4(core_str_t body, size_t *pos, uint32_t *code_point) {
    bool valid = true;
    uint32_t value = 0;
    if (body.len - *pos < 4) return false;
    for (size_t step = 0; step < 4; step++) {
        value = (value << 4) | hex_value((unsigned char)body.ptr[*pos + step], &valid);
    }
    *pos += 4;
    *code_point = value;
    return valid;
}

static unsigned char low_byte(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    unsigned char result = 0u;
    if (masked <= 0xFFu) memcpy(&result, &masked, 1);
    return result;
}

static size_t encode_utf8(uint32_t code_point, unsigned char buf[4]) {
    if (code_point < UTF8_ONE_BYTE_LIMIT) { buf[0] = low_byte(code_point); return 1; }
    if (code_point < UTF8_TWO_BYTE_LIMIT) {
        buf[0] = low_byte(UTF8_TWO_BYTE_LEAD | (code_point >> 6));
        buf[1] = low_byte(UTF8_CONTINUATION | (code_point & UTF8_CONTINUATION_MASK));
        return 2;
    }
    if (code_point < UNICODE_SUPPLEMENTARY_FIRST) {
        buf[0] = low_byte(UTF8_THREE_BYTE_LEAD | (code_point >> 12));
        buf[1] = low_byte(UTF8_CONTINUATION | ((code_point >> 6) & UTF8_CONTINUATION_MASK));
        buf[2] = low_byte(UTF8_CONTINUATION | (code_point & UTF8_CONTINUATION_MASK));
        return 3;
    }
    buf[0] = low_byte(UTF8_FOUR_BYTE_LEAD | (code_point >> 18));
    buf[1] = low_byte(UTF8_CONTINUATION | ((code_point >> 12) & UTF8_CONTINUATION_MASK));
    buf[2] = low_byte(UTF8_CONTINUATION | ((code_point >> 6) & UTF8_CONTINUATION_MASK));
    buf[3] = low_byte(UTF8_CONTINUATION | (code_point & UTF8_CONTINUATION_MASK));
    return 4;
}

static bool combine_surrogate(core_str_t body, size_t *pos, uint32_t high, uint32_t *combined) {
    uint32_t low = 0;
    if (body.len - *pos < 2 || body.ptr[*pos] != '\\' || body.ptr[*pos + 1] != 'u') return false;
    *pos += 2;
    if (!parse_u4(body, pos, &low)) return false;
    if (low < UTF16_LOW_SURROGATE_FIRST || low > UTF16_LOW_SURROGATE_LAST) return false;
    *combined = UNICODE_SUPPLEMENTARY_FIRST + (((high - UTF16_HIGH_SURROGATE_FIRST) << 10) |
                (low - UTF16_LOW_SURROGATE_FIRST));
    return true;
}

static bool decode_u_escape(core_str_t body, size_t *pos, unsigned char buf[4], size_t *buf_len) {
    uint32_t code = 0;
    if (!parse_u4(body, pos, &code)) return false;
    if (code >= UTF16_HIGH_SURROGATE_FIRST && code <= UTF16_HIGH_SURROGATE_LAST) {
        if (!combine_surrogate(body, pos, code, &code)) return false;
    } else if (code >= UTF16_LOW_SURROGATE_FIRST && code <= UTF16_LOW_SURROGATE_LAST) {
        return false;
    }
    *buf_len = encode_utf8(code, buf);
    return true;
}

static bool decode_escape(core_str_t body, size_t *pos, unsigned char buf[4], size_t *buf_len) {
    static const char esc_from[] = "\"\\/bfnrt";
    static const unsigned char esc_to[] = {'"', '\\', '/', '\b', '\f', '\n', '\r', '\t'};
    char marker;
    if (*pos >= body.len) return false;
    marker = body.ptr[*pos];
    *pos += 1;
    if (marker == 'u') return decode_u_escape(body, pos, buf, buf_len);
    for (size_t index = 0; index < sizeof esc_from - 1; index++) {
        if (marker == esc_from[index]) { buf[0] = esc_to[index]; *buf_len = 1; return true; }
    }
    return false;
}

static bool decode_one_char(core_str_t body, size_t *pos, unsigned char decoded[4], size_t *decoded_len) {
    char curr = body.ptr[*pos];
    *pos += 1;
    if (curr == '\\') return decode_escape(body, pos, decoded, decoded_len);
    decoded[0] = (unsigned char)curr;
    *decoded_len = 1;
    return true;
}

bool facebook_decode_prefix(core_str_t body, uint64_t quote_offset, uint8_t dst[FACEBOOK_CHECK_PREFIX_BYTES],
                            uint8_t *out_len) {
    size_t pos;
    uint8_t written = 0;
    if (body.ptr == NULL || quote_offset >= body.len || body.ptr[quote_offset] != '"') return false;
    pos = (size_t)quote_offset + 1;
    while (pos < body.len && written < FACEBOOK_CHECK_PREFIX_BYTES && body.ptr[pos] != '"') {
        unsigned char decoded[4];
        size_t decoded_len = 0;
        size_t room = FACEBOOK_CHECK_PREFIX_BYTES - written;
        size_t copy;
        if (!decode_one_char(body, &pos, decoded, &decoded_len)) return false;
        copy = decoded_len <= room ? decoded_len : room;
        memcpy(dst + written, decoded, copy);
        for (size_t step = 0; step < copy; step++) written += 1u;
    }
    *out_len = written;
    return true;
}

static bool read_error_code(const jpull_tok_t *tok, facebook_error_info *info) {
    if (info->has_code || tok->kind != JP_NUMBER || tok->overlong) return false;
    if (!facebook_pull_read_u32(tok->text, &info->code)) return false;
    info->has_code = true;
    return true;
}

static bool read_error_subcode(const jpull_tok_t *tok, facebook_error_info *info) {
    if (info->has_subcode || tok->kind != JP_NUMBER || tok->overlong) return false;
    info->has_subcode = true;
    return facebook_pull_read_u32(tok->text, &info->subcode);
}

static bool read_error_field(facebook_parse_work *work, core_str_t key, facebook_error_info *info) {
    bool is_code = key_equals(key, "code");
    bool is_subcode = key_equals(key, "error_subcode");
    bool is_message = key_equals(key, "message");
    jpull_tok_t tok;
    if (jpull_next(&work->pull, &tok) == JP_ERROR) return false;
    if (is_code) return read_error_code(&tok, info);
    if (is_subcode) return read_error_subcode(&tok, info);
    if (is_message) {
        if (info->has_message || tok.kind != JP_STRING) return false;
        info->has_message = true;
        if (!tok.overlong && tok.text.len > 0) facebook_sanitize_msg(tok.text, info->msg, &info->msg_bytes);
        return true;
    }
    return facebook_pull_skip_value(&work->pull, &tok);
}

static bool read_error_object(facebook_parse_work *work, facebook_error_info *info) {
    jpull_tok_t tok;
    if (jpull_next(&work->pull, &tok) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = jpull_next(&work->pull, &tok);
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY || !read_error_field(work, tok.text, info)) return false;
    }
}

static bool read_error_member(facebook_parse_work *work, core_str_t key, bool *seen_error, facebook_error_info *info) {
    jpull_tok_t tok;
    if (key_equals(key, "error")) {
        if (*seen_error || !read_error_object(work, info)) return false;
        *seen_error = true;
        return true;
    }
    if (jpull_next(&work->pull, &tok) == JP_ERROR) return false;
    return facebook_pull_skip_value(&work->pull, &tok);
}

bool facebook_parse_error_body(facebook_parse_work *work, core_str_t body, facebook_error_info *info) {
    jpull_tok_t tok;
    bool seen_error = false;
    memset(info, 0, sizeof *info);
    if (!facebook_pull_open(work, body) || jpull_next(&work->pull, &tok) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = jpull_next(&work->pull, &tok);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !read_error_member(work, tok.text, &seen_error, info)) return false;
    }
    info->valid = seen_error && info->has_code && jpull_next(&work->pull, &tok) == JP_END;
    return info->valid;
}
