#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/jlex/jlex.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

bool gbp_json_u32(core_str_t text, uint32_t *out) {
    uint64_t value = 0; if (text.len == 0 || text.len > GBP_U32_DIGITS_MAX) return false;
    for (size_t idx = 0; idx < text.len; idx++) {
        unsigned char ch_val = (unsigned char)text.ptr[idx]; if (ch_val < '0' || ch_val > '9') return false;
        value = value * CORE_DECIMAL_BASE + (uint64_t)(ch_val - '0');
    }
    if (value > UINT32_MAX) return false; memcpy(out, &value, sizeof *out);
    return true;
}

static void gbp_parse_copy_decoded_prefix(core_str_t src, gbp_error_fields *error) {
    size_t offset = 0;
    size_t limit = sizeof error->message;
    if (src.ptr == NULL) return;
    while (offset < src.len) {
        size_t step = json_utf8_seq_len((const unsigned char *)src.ptr + offset, src.len - offset);
        if (step == 0 || step > limit - offset) break;
        offset += step;
    }
    if (offset > 0) memcpy(error->message, src.ptr, offset);
    memcpy(&error->message_bytes, &offset, sizeof error->message_bytes);
}

static void gbp_parse_copy_overlong_prefix(core_str_t body, uint64_t quote_offset, gbp_error_fields *error) {
    jlex_t lexer;
    jlex_res_t result = JLEX_MORE;
    uint64_t pos;
    core_str_t text;
    if (body.ptr == NULL || quote_offset >= body.len) return;
    jlex_init(&lexer, error->message, sizeof error->message, SIZE_MAX);
    jlex_str(&lexer, quote_offset);
    pos = quote_offset + 1u;
    while (pos < body.len && result == JLEX_MORE) {
        unsigned char byte_val = (unsigned char)body.ptr[pos];
        result = jlex_byte(&lexer, byte_val, pos);
        pos += 1u;
    }
    if (result == JLEX_ERR && jlex_err(&lexer) != JLEX_E_NOMEM) return;
    if (result != JLEX_STR && result != JLEX_ERR) return;
    text = jlex_text(&lexer);
    memcpy(&error->message_bytes, &text.len, sizeof error->message_bytes);
}

static bool take_error_code(const jpull_tok_t *tok, gbp_error_fields *error) {
    if (error->seen_code != 0) {
        error->bad_shape = 1;
        return false;
    }
    if (tok->kind != JP_NUMBER || tok->overlong) return false;
    error->seen_code = 1;
    return gbp_json_u32(tok->text, &error->code);
}

static bool take_error_status(const jpull_tok_t *tok, gbp_error_fields *error) {
    if (error->seen_status != 0) {
        error->bad_shape = 1;
        return false;
    }
    if (tok->kind != JP_STRING || tok->overlong) return false;
    error->seen_status = 1;
    return gbp_json_copy_capped(tok->text, error->status, sizeof error->status, &error->status_bytes);
}

static bool take_error_message(const jpull_tok_t *tok, core_str_t body, gbp_error_fields *error) {
    if (error->seen_message != 0) {
        error->bad_shape = 1;
        return false;
    }
    if (tok->kind != JP_STRING) return false;
    error->seen_message = 1;
    if (tok->overlong) {
        gbp_parse_copy_overlong_prefix(body, tok->offset, error);
    } else {
        gbp_parse_copy_decoded_prefix(tok->text, error);
    }
    return true;
}

static bool handle_error_key(jpull_t *parser, core_str_t key, core_str_t body, gbp_error_fields *error) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(parser, &tok);
    if (core_str_eq(key, core_str_from_cstr("code"))) return take_error_code(&tok, error);
    if (core_str_eq(key, core_str_from_cstr("status"))) return take_error_status(&tok, error);
    if (core_str_eq(key, core_str_from_cstr("message"))) return take_error_message(&tok, body, error);
    return gbp_json_skip_value(parser, kind);
}

static bool parse_error_object(jpull_t *parser, core_str_t body, gbp_error_fields *error) {
    char key_buf[GBP_KEY_BUF_BYTES];
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(parser, &tok);
    if (kind != JP_BEGIN_OBJ) return false;
    for (kind = jpull_next(parser, &tok); kind == JP_KEY; kind = jpull_next(parser, &tok)) {
        if (!tok.overlong && tok.text.len <= sizeof key_buf) {
            core_str_t key;
            memcpy(key_buf, tok.text.ptr, tok.text.len);
            key = (core_str_t){key_buf, tok.text.len};
            if (!handle_error_key(parser, key, body, error)) return false;
            continue;
        }
        kind = jpull_next(parser, &tok);
        if (!gbp_json_skip_value(parser, kind)) return false;
    }
    return kind == JP_END_OBJ;
}

static bool take_error_member(gbp_parse_work *work, const jpull_tok_t *tok, core_str_t body) {
    jpull_tok_t value_tok;
    jpull_kind_t kind;
    if (!tok->overlong && core_str_eq(tok->text, core_str_from_cstr("error"))) {
        if (work->error.has_error != 0) {
            work->error.bad_shape = 1;
            return false;
        }
        if (!parse_error_object(&work->parser, body, &work->error)) return false;
        work->error.has_error = 1;
        return true;
    }
    kind = jpull_next(&work->parser, &value_tok);
    return gbp_json_skip_value(&work->parser, kind);
}

bool gbp_json_parse_error(gbp_parse_work *work, core_str_t body) {
    jpull_tok_t tok;
    jpull_kind_t kind;
    memset(&work->error, 0, sizeof work->error);
    if (!gbp_json_open(work, body)) return false;
    if (jpull_next(&work->parser, &tok) != JP_BEGIN_OBJ) return false;
    for (kind = jpull_next(&work->parser, &tok); kind == JP_KEY; kind = jpull_next(&work->parser, &tok)) {
        if (!take_error_member(work, &tok, body)) return false;
    }
    return kind == JP_END_OBJ && gbp_json_expect_end(&work->parser) && work->error.has_error != 0;
}
