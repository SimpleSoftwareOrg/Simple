#include "systems/posting/channels/facebook/src/facebook_parse_priv.h"

#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { ANSWER_DEPTH_MAX = 16, U32_DIGITS_MAX = sizeof "4294967295" - 1, U_ESCAPE_DIGITS = 4, U_ESCAPE_MARK_BYTES = sizeof "\\u" - 1, HEX_DIGIT_BITS = 4 };

static bool key_equals(core_str_t key, const char *word) {
    size_t word_len = strlen(word);
    return key.len == word_len && memcmp(key.ptr, word, word_len) == 0;
}

bool facebook_pull_open(facebook_parse_work *work, core_str_t body) {
    jpull_limits_t limits = jpull_limits_default();
    if (body.ptr == NULL && body.len > 0) return false;
    limits.skip_overlong = true;
    limits.max_depth = ANSWER_DEPTH_MAX;
    if (!jpull_init(&work->pull, work->scratch, sizeof work->scratch, &limits)) return false;
    return jpull_feed(&work->pull, body, true);
}

static bool token_stops(jpull_kind_t kind) {
    return kind == JP_ERROR || kind == JP_END || kind == JP_NEED_MORE;
}

bool facebook_pull_skip_value(jpull_t *pull, jpull_tok_t *first) {
    uint32_t depth = 0;
    jpull_tok_t tok = *first;
    if (token_stops(tok.kind)) return false;
    for (;;) {
        if (tok.kind == JP_BEGIN_OBJ || tok.kind == JP_BEGIN_ARR) depth += 1u;
        else if (tok.kind == JP_END_OBJ || tok.kind == JP_END_ARR) {
            if (depth == 0u) return false;
            depth -= 1u;
        }
        if (depth == 0u) return true;
        if (token_stops(jpull_next(pull, &tok))) return false;
    }
}

bool facebook_pull_read_u32(core_str_t text, uint32_t *result) {
    uint64_t value = 0;
    if (text.ptr == NULL || text.len > U32_DIGITS_MAX || !core_parse_u64(text, &value)) return false;
    return core_narrow_u32(value, result);
}

void facebook_sanitize_msg(core_str_t src, char dst[FACEBOOK_ERROR_MSG_MAX_BYTES], uint16_t *out_len) {
    size_t cut = facebook_utf8_cut_len(src, FACEBOOK_ERROR_MSG_MAX_BYTES);
    uint16_t written = 0;
    for (size_t index = 0; index < cut; index++) {
        dst[index] = src.ptr[index];
        if (core_ascii_control((unsigned char)src.ptr[index])) dst[index] = ' ';
        written += 1u;
    }
    *out_len = written;
}

static bool parse_u4(core_str_t body, size_t *pos, uint32_t *code_point) {
    uint32_t value = 0;
    if (body.len - *pos < U_ESCAPE_DIGITS) return false;
    for (size_t step = 0; step < U_ESCAPE_DIGITS; step++) {
        int32_t digit = core_parse_hex_nibble(body.ptr[*pos + step]);
        if (digit < 0) return false;
        value = (value << HEX_DIGIT_BITS) | (uint32_t)digit;
    }
    *pos += U_ESCAPE_DIGITS;
    *code_point = value;
    return true;
}

static size_t utf8_length(uint32_t code_point) {
    if (code_point < UTF8_ONE_BYTE_LIMIT) return 1;
    if (code_point < UTF8_TWO_BYTE_LIMIT) return UTF8_MULTIBYTE_MIN_LENGTH;
    return code_point < UNICODE_SUPPLEMENTARY_FIRST ? UTF8_BMP_MAX_LENGTH : UTF8_MAX_LENGTH;
}

static size_t encode_utf8(uint32_t code_point, unsigned char buf[UTF8_MAX_LENGTH]) {
    static const uint32_t leads[UTF8_MAX_LENGTH] = {0, UTF8_TWO_BYTE_LEAD, UTF8_THREE_BYTE_LEAD, UTF8_FOUR_BYTE_LEAD};
    size_t length = utf8_length(code_point);
    uint32_t rest = code_point;
    for (size_t place = length - 1; place > 0; place--) {
        buf[place] = UTF8_CONTINUATION | (rest & UTF8_CONTINUATION_MASK);
        rest >>= UTF8_CONTINUATION_BITS;
    }
    buf[0] = (leads[length - 1] | rest) & UINT8_MAX;
    return length;
}

static bool combine_surrogate(core_str_t body, size_t *pos, uint32_t high, uint32_t *combined) {
    uint32_t low = 0;
    if (body.len - *pos < U_ESCAPE_MARK_BYTES || body.ptr[*pos] != '\\' || body.ptr[*pos + 1] != 'u') return false;
    *pos += U_ESCAPE_MARK_BYTES;
    if (!parse_u4(body, pos, &low)) return false;
    if (low < UTF16_LOW_SURROGATE_FIRST || low > UTF16_LOW_SURROGATE_LAST) return false;
    *combined = UNICODE_SUPPLEMENTARY_FIRST + (((high - UTF16_HIGH_SURROGATE_FIRST) << UTF16_SURROGATE_PAYLOAD_BITS) |
                (low - UTF16_LOW_SURROGATE_FIRST));
    return true;
}

static bool decode_u_escape(core_str_t body, size_t *pos, unsigned char buf[UTF8_MAX_LENGTH], size_t *buf_len) {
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

static bool decode_escape(core_str_t body, size_t *pos, unsigned char buf[UTF8_MAX_LENGTH], size_t *buf_len) {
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

static bool decode_one_char(core_str_t body, size_t *pos, unsigned char decoded[UTF8_MAX_LENGTH], size_t *decoded_len) {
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
        unsigned char decoded[UTF8_MAX_LENGTH];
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
