#include <string.h>

#include "lib/fmt/pagetree/src/pagetree_internal.h"

enum {
    PAGETREE_DECIMAL_BASE = 10,
    PAGETREE_BOX_FIELDS = 4
};


enum { BOX_LEFT, BOX_TOP, BOX_WIDTH, BOX_HEIGHT };
pagetree_code pagetree_map_jpull_err(jpull_err_t err) {
    if (err == JPULL_E_UTF8) {
        return PAGETREE_E_JSON_UTF8;
    }
    if (err == JPULL_E_DEPTH) {
        return PAGETREE_E_JSON_DEPTH;
    }
    if (err == JPULL_E_NUMBER) {
        return PAGETREE_E_JSON_NUMBER;
    }
    return PAGETREE_E_JSON_SYNTAX;
}

jpull_kind_t pagetree_next_token(pagetree_json_cursor *cursor) {
    jpull_kind_t kind = jpull_next(cursor->pull, &cursor->token);
    if (kind == JP_ERROR) {
        cursor->error = pagetree_map_jpull_err(cursor->token.err);
        return JP_ERROR;
    }
    if (kind == JP_NEED_MORE) {
        cursor->error = PAGETREE_E_JSON_SYNTAX;
        return JP_ERROR;
    }
    return kind;
}

static bool pagetree_digits_only(core_str_t text) {
    if (text.len == 0u) {
        return false;
    }
    if (text.len > 1u && text.ptr[0] == '0') {
        return false;
    }
    for (size_t index = 0u; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < (unsigned char)'0' || byte > (unsigned char)'9') {
            return false;
        }
    }
    return true;
}

static bool pagetree_accum_u32(core_str_t text, uint32_t limit, uint32_t *value_out) {
    uint32_t accum = 0u;
    for (size_t index = 0u; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        uint32_t digit = (uint32_t)(byte - (unsigned char)'0');
        if (digit > limit || accum > (limit - digit) / (uint32_t)PAGETREE_DECIMAL_BASE) {
            return false;
        }
        accum = accum * (uint32_t)PAGETREE_DECIMAL_BASE + digit;
    }
    *value_out = accum;
    return true;
}

static bool pagetree_read_number_text(pagetree_json_cursor *cursor, core_str_t *text_out) {
    jpull_kind_t kind = pagetree_next_token(cursor);
    if (kind == JP_ERROR) {
        return false;
    }
    if (kind != JP_NUMBER) {
        cursor->error = PAGETREE_E_BAD_TYPE;
        return false;
    }
    *text_out = cursor->token.text;
    return true;
}

bool pagetree_size_to_u32(size_t value, uint32_t *out) {
    if (out == NULL || value > (size_t)UINT32_MAX) {
        return false;
    }
    memcpy(out, &value, sizeof *out);
    return true;
}

bool pagetree_read_u32(pagetree_json_cursor *cursor, uint32_t limit, pagetree_code over_code, uint32_t *out) {
    core_str_t text = {NULL, 0u};
    if (!pagetree_read_number_text(cursor, &text)) {
        return false;
    }
    if (!pagetree_digits_only(text)) {
        cursor->error = PAGETREE_E_JSON_NUMBER;
        return false;
    }
    uint32_t parsed = 0u;
    if (!pagetree_accum_u32(text, limit, &parsed)) {
        cursor->error = over_code;
        return false;
    }
    *out = parsed;
    return true;
}

static bool pagetree_apply_signed(bool negative, uint32_t magnitude, int32_t *out) {
    if (negative) {
        if (magnitude > (uint32_t)INT32_MAX + 1u) {
            return false;
        }
        uint32_t raw_neg = 0u - magnitude;
        int32_t result = 0;
        memcpy(&result, &raw_neg, sizeof result);
        *out = result;
        return true;
    }
    if (magnitude > (uint32_t)INT32_MAX) {
        return false;
    }
    int32_t result = 0;
    memcpy(&result, &magnitude, sizeof result);
    *out = result;
    return true;
}

static bool pagetree_strip_sign(core_str_t *text, bool *negative_out) {
    if (text->len == 0u) {
        return false;
    }
    *negative_out = false;
    if (text->ptr[0] == '-') {
        *negative_out = true;
        text->ptr++;
        text->len--;
    }
    if (!pagetree_digits_only(*text)) {
        return false;
    }
    return !(*negative_out && text->len == 1u && text->ptr[0] == '0');
}

static bool pagetree_parse_signed_text(core_str_t text, int32_t *out) {
    bool negative = false;
    if (!pagetree_strip_sign(&text, &negative)) {
        return false;
    }
    uint32_t limit = negative ? (uint32_t)INT32_MAX + 1u : (uint32_t)INT32_MAX;
    uint32_t magnitude = 0u;
    if (!pagetree_accum_u32(text, limit, &magnitude)) {
        return false;
    }
    return pagetree_apply_signed(negative, magnitude, out);
}

bool pagetree_read_i32(pagetree_json_cursor *cursor, int32_t *out) {
    jpull_kind_t kind = pagetree_next_token(cursor);
    if (kind == JP_ERROR) {
        return false;
    }
    if (kind != JP_NUMBER) {
        cursor->error = PAGETREE_E_BAD_BOX;
        return false;
    }
    if (!pagetree_parse_signed_text(cursor->token.text, out)) {
        cursor->error = PAGETREE_E_JSON_NUMBER;
        return false;
    }
    return true;
}

bool pagetree_read_bool(pagetree_json_cursor *cursor, bool *out) {
    jpull_kind_t kind = pagetree_next_token(cursor);
    if (kind == JP_ERROR) {
        return false;
    }
    if (kind == JP_TRUE) {
        *out = true;
        return true;
    }
    if (kind == JP_FALSE) {
        *out = false;
        return true;
    }
    cursor->error = PAGETREE_E_BAD_TYPE;
    return false;
}

static bool pagetree_expect_box_kind(pagetree_json_cursor *cursor, jpull_kind_t wanted) {
    jpull_kind_t kind = pagetree_next_token(cursor);
    if (kind == JP_ERROR) {
        return false;
    }
    if (kind != wanted) {
        cursor->error = PAGETREE_E_BAD_BOX;
        return false;
    }
    return true;
}

bool pagetree_parse_box(pagetree_json_cursor *cursor, pagetree_box *box) {
    if (!pagetree_expect_box_kind(cursor, JP_BEGIN_ARR)) {
        return false;
    }
    int32_t coords[PAGETREE_BOX_FIELDS] = {0, 0, 0, 0};
    for (size_t index = 0u; index < (size_t)PAGETREE_BOX_FIELDS; index++) {
        if (!pagetree_read_i32(cursor, &coords[index])) {
            return false;
        }
    }
    if (!pagetree_expect_box_kind(cursor, JP_END_ARR)) {
        return false;
    }
    *box = (pagetree_box){coords[BOX_LEFT], coords[BOX_TOP], coords[BOX_WIDTH], coords[BOX_HEIGHT]};
    return true;
}
