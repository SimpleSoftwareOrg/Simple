#include "lib/fmt/a2uiwire/src/a2uiwire_priv.h"

enum { ESCAPE_PAIR = sizeof "\\n" - 1, TRUE_OR_NULL = sizeof "true" - 1, FALSE_BYTES = sizeof "false" - 1 };

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"

bool a2ui_fail_event(a2ui_in_event_t *out, a2ui_in_reason_t reason, uint64_t offset) {
    memset(out, 0, sizeof *out);
    out->kind = A2UI_IN_REFUSED;
    out->reason = reason;
    out->error_offset = offset;
    return false;
}

a2ui_in_reason_t a2ui_map_pull_error(jpull_err_t err) {
    if (err == JPULL_E_UTF8) {
        return A2UI_REASON_BAD_UTF8;
    }
    if (err == JPULL_E_DEPTH) {
        return A2UI_REASON_DEPTH;
    }
    if (err == JPULL_E_KEY) {
        return A2UI_REASON_UNKNOWN_KIND;
    }
    return A2UI_REASON_BAD_JSON;
}

bool a2ui_fail_from_tok(a2ui_in_event_t *out, const jpull_tok_t *tok) {
    if (tok->kind == JP_ERROR) {
        return a2ui_fail_event(out, a2ui_map_pull_error(tok->err), tok->offset);
    }
    return a2ui_fail_event(out, A2UI_REASON_BAD_JSON, tok->offset);
}

bool a2ui_pull_start(a2ui_scratch_t *scratch, core_str_t text) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = A2UI_MAX_DEPTH;
    limits.skip_overlong = true;
    return jpull_init(&scratch->pull, scratch->room, sizeof scratch->room, &limits) &&
           jpull_feed(&scratch->pull, text, true);
}

bool a2ui_check_utf8(core_str_t text, uint64_t *bad_offset) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t pos = 0;
    while (pos < text.len) {
        size_t step = json_utf8_seq_len(bytes + pos, text.len - pos);
        if (step == 0) {
            if (bad_offset != NULL) {
                *bad_offset = (uint64_t)pos;
            }
            return false;
        }
        pos += step;
    }
    return true;
}

bool a2ui_str_eq_cstr(core_str_t text, const char *literal) {
    size_t lit_len = strlen(literal);
    return text.len == lit_len && memcmp(text.ptr, literal, lit_len) == 0;
}

static size_t trim_utf8_boundary(const char *bytes, size_t max_len) {
    size_t cut = max_len;
    while (cut > 0 && (unsigned char)bytes[cut] >= UTF8_CONTINUATION && (unsigned char)bytes[cut] <= UTF8_CONTINUATION_LAST) {
        cut--;
    }
    return cut;
}

bool a2ui_copy_slot(in_ctx_t *ctx, const str_slot_t *slot, const jpull_tok_t *tok) {
    if (tok->kind != JP_STRING) {
        a2ui_in_reason_t reason = tok->kind == JP_ERROR ? a2ui_map_pull_error(tok->err) : A2UI_REASON_BAD_FIELD;
        return a2ui_fail_event(ctx->out, reason, tok->offset);
    }
    if (tok->overlong || tok->text.len >= slot->cap) {
        return a2ui_fail_event(ctx->out, A2UI_REASON_BAD_FIELD, tok->offset);
    }
    if (tok->text.len > 0 && memchr(tok->text.ptr, '\0', tok->text.len) != NULL) {
        return a2ui_fail_event(ctx->out, A2UI_REASON_BAD_FIELD, tok->offset);
    }
    if (tok->text.len > 0) {
        memcpy(slot->dst, tok->text.ptr, tok->text.len);
    }
    slot->dst[tok->text.len] = '\0';
    *slot->out_len = tok->text.len;
    return true;
}

bool a2ui_copy_trunc_slot(in_ctx_t *ctx, const str_slot_t *slot, const jpull_tok_t *tok) {
    if (tok->kind != JP_STRING) {
        a2ui_in_reason_t reason = tok->kind == JP_ERROR ? a2ui_map_pull_error(tok->err) : A2UI_REASON_BAD_FIELD;
        return a2ui_fail_event(ctx->out, reason, tok->offset);
    }
    if (tok->overlong) {
        slot->dst[0] = '\0';
        *slot->out_len = 0;
        *slot->truncated = true;
        return true;
    }
    size_t copy_len = tok->text.len >= slot->cap ? trim_utf8_boundary(tok->text.ptr, slot->cap - 1u) : tok->text.len;
    *slot->truncated = tok->text.len >= slot->cap;
    if (copy_len > 0) {
        memcpy(slot->dst, tok->text.ptr, copy_len);
    }
    slot->dst[copy_len] = '\0';
    *slot->out_len = copy_len;
    return true;
}

static bool is_invalid_value_start(jpull_kind_t kind) {
    return kind == JP_END || kind == JP_NEED_MORE || kind == JP_END_OBJ ||
           kind == JP_END_ARR || kind == JP_KEY;
}

static size_t scan_json_string_end(core_str_t line, size_t start) {
    size_t pos = start + 1u;
    while (pos < line.len) {
        char ch_val = line.ptr[pos];
        if (ch_val == '\\') {
            pos += ESCAPE_PAIR;
        } else if (ch_val == '"') {
            return pos + 1u;
        } else {
            pos += 1u;
        }
    }
    return line.len;
}

static bool is_num_char(char ch_val) {
    unsigned char byte = (unsigned char)ch_val;
    return (byte >= '0' && byte <= '9') || byte == '-' || byte == '+' ||
           byte == '.' || byte == 'e' || byte == 'E';
}

static size_t scan_json_number_end(core_str_t line, size_t start) {
    size_t pos = start;
    while (pos < line.len && is_num_char(line.ptr[pos])) {
        pos += 1u;
    }
    return pos;
}

static bool is_skip_failure(jpull_kind_t kind) {
    return kind == JP_ERROR || kind == JP_END || kind == JP_NEED_MORE;
}

bool a2ui_skip_nested(in_ctx_t *ctx, size_t *end_offset) {
    size_t depth = 1;
    jpull_tok_t tok;
    while (depth > 0) {
        jpull_kind_t kind = jpull_next(ctx->pull, &tok);
        if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) {
            depth++;
        } else if (kind == JP_END_OBJ || kind == JP_END_ARR) {
            depth--;
        } else if (is_skip_failure(kind)) {
            return a2ui_fail_from_tok(ctx->out, &tok);
        }
    }
    if (end_offset != NULL) {
        *end_offset = (size_t)tok.offset + 1u;
    }
    return true;
}

static size_t scalar_end_offset(core_str_t line, const jpull_tok_t *first) {
    size_t start = (size_t)first->offset;
    if (first->kind == JP_STRING) {
        return scan_json_string_end(line, start);
    }
    if (first->kind == JP_NUMBER) {
        return scan_json_number_end(line, start);
    }
    if (first->kind == JP_TRUE || first->kind == JP_NULL) {
        return start + TRUE_OR_NULL;
    }
    if (first->kind == JP_FALSE) {
        return start + FALSE_BYTES;
    }
    return start;
}

static bool skip_value_body(in_ctx_t *ctx, const jpull_tok_t *first, size_t *end_out) {
    if (first->kind == JP_BEGIN_OBJ || first->kind == JP_BEGIN_ARR) {
        return a2ui_skip_nested(ctx, end_out);
    }
    if (is_invalid_value_start(first->kind)) {
        return a2ui_fail_from_tok(ctx->out, first);
    }
    *end_out = scalar_end_offset(ctx->line, first);
    return true;
}

bool a2ui_skip_value(in_ctx_t *ctx, const jpull_tok_t *first, a2ui_span_t *span_out) {
    if (first->kind == JP_ERROR) {
        return a2ui_fail_from_tok(ctx->out, first);
    }
    size_t start = (size_t)first->offset;
    size_t end = start;
    if (!skip_value_body(ctx, first, &end)) {
        return false;
    }
    if (span_out != NULL) {
        span_out->offset = start;
        span_out->len = end >= start ? end - start : 0;
    }
    return true;
}
