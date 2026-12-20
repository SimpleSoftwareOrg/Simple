#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

static bool parse_u32_decimal(core_str_t text, uint32_t *out) {
    uint64_t value = 0;
    if (text.len == 0 || text.len > 10) return false;
    for (size_t idx = 0; idx < text.len; idx++) {
        unsigned char ch_val = (unsigned char)text.ptr[idx];
        if (ch_val < '0' || ch_val > '9') return false;
        value = value * 10u + (uint64_t)(ch_val - '0');
    }
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static void copy_msg_prefix(core_str_t src, gbp_error_fields *error) {
    size_t copy = src.len <= sizeof error->message ? src.len : sizeof error->message;
    if (copy > 0) memcpy(error->message, src.ptr, copy);
    memcpy(&error->message_bytes, &copy, sizeof error->message_bytes);
}

static bool take_error_code(const jpull_tok_t *tok, gbp_error_fields *error) {
    if (error->seen_code != 0 || tok->kind != JP_NUMBER || tok->overlong) return false;
    error->seen_code = 1;
    return parse_u32_decimal(tok->text, &error->code);
}

static bool take_error_status(const jpull_tok_t *tok, gbp_error_fields *error) {
    if (error->seen_status != 0 || tok->kind != JP_STRING || tok->overlong) return false;
    error->seen_status = 1;
    return gbp_json_copy_capped(tok->text, error->status, sizeof error->status, &error->status_bytes);
}

static bool take_error_message(const jpull_tok_t *tok, gbp_error_fields *error) {
    if (error->seen_message != 0 || tok->kind != JP_STRING) return false;
    error->seen_message = 1;
    if (!tok->overlong) copy_msg_prefix(tok->text, error);
    return true;
}

static bool handle_error_key(jpull_t *parser, const char *key_buf, size_t key_len, gbp_error_fields *error) {
    core_str_t key = {key_buf, key_len};
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(parser, &tok);
    if (core_str_eq(key, core_str_from_cstr("code"))) return take_error_code(&tok, error);
    if (core_str_eq(key, core_str_from_cstr("status"))) return take_error_status(&tok, error);
    if (core_str_eq(key, core_str_from_cstr("message"))) return take_error_message(&tok, error);
    return gbp_json_skip_value(parser, kind);
}

static bool parse_error_object(jpull_t *parser, gbp_error_fields *error) {
    char key_buf[GBP_KEY_BUF_BYTES];
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(parser, &tok);
    if (kind != JP_BEGIN_OBJ) return false;
    for (kind = jpull_next(parser, &tok); kind == JP_KEY; kind = jpull_next(parser, &tok)) {
        if (!tok.overlong && tok.text.len <= sizeof key_buf) {
            memcpy(key_buf, tok.text.ptr, tok.text.len);
            if (!handle_error_key(parser, key_buf, tok.text.len, error)) return false;
            continue;
        }
        kind = jpull_next(parser, &tok);
        if (!gbp_json_skip_value(parser, kind)) return false;
    }
    return kind == JP_END_OBJ;
}

static bool take_error_member(gbp_parse_work *work, const jpull_tok_t *tok) {
    jpull_tok_t value_tok;
    jpull_kind_t kind;
    if (!tok->overlong && core_str_eq(tok->text, core_str_from_cstr("error"))) {
        if (work->error.has_error != 0 || !parse_error_object(&work->parser, &work->error)) return false;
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
        if (!take_error_member(work, &tok)) return false;
    }
    return kind == JP_END_OBJ && gbp_json_expect_end(&work->parser) && work->error.has_error != 0;
}
