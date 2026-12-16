#include "systems/outside/icash/icash_doc/icash_doc.h"
#include "systems/outside/icash/icash_text/icash_text.h"

static const char list_prefix[] = "{\"data\":{\"Data\":[";

static bool reader_init(icash_doc_reader *reader) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = ICASH_DOC_DEPTH;
    limits.skip_overlong = true;
    reader->pending = (core_str_t){NULL, 0};
    return jpull_init(&reader->pull, reader->strings, sizeof reader->strings, &limits);
}

bool icash_doc_open(icash_doc_reader *reader, core_str_t body) {
    if (!reader_init(reader) || (body.ptr == NULL && body.len > 0)) return false;
    return jpull_feed(&reader->pull, body, true);
}

uint32_t icash_doc_prefix_bytes(void) { return sizeof list_prefix - 1u; }

static bool after_a_comma(core_str_t body, uint32_t offset) {
    uint32_t position = offset;
    while (position > 0) {
        char byte = body.ptr[--position];
        if (byte != ' ' && byte != '\t' && byte != '\n' && byte != '\r') return byte == ',';
    }
    return false;
}

bool icash_doc_resume(icash_doc_reader *reader, core_str_t body, uint32_t offset) {
    core_str_t prefix = {list_prefix, sizeof list_prefix - 1u};
    if (body.ptr == NULL || offset < prefix.len || offset >= body.len || !after_a_comma(body, offset)) return false;
    if (!reader_init(reader) || !jpull_feed(&reader->pull, prefix, false)) return false;
    reader->pending = (core_str_t){body.ptr + offset, body.len - offset};
    return true;
}

jpull_kind_t icash_doc_next(icash_doc_reader *reader) {
    jpull_kind_t kind = jpull_next(&reader->pull, &reader->token);
    if (kind == JP_NEED_MORE && reader->pending.ptr != NULL) {
        core_str_t rest = reader->pending;
        reader->pending = (core_str_t){NULL, 0};
        if (!jpull_feed(&reader->pull, rest, true)) return JP_ERROR;
        kind = jpull_next(&reader->pull, &reader->token);
    }
    return kind == JP_NEED_MORE ? JP_ERROR : kind;
}

static bool opens(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool closes(jpull_kind_t kind) {
    return kind == JP_END_OBJ || kind == JP_END_ARR;
}

bool icash_doc_skip(icash_doc_reader *reader, jpull_kind_t first) {
    size_t depth = opens(first) ? 1 : 0;
    if (first == JP_ERROR || first == JP_END || closes(first)) return false;
    while (depth > 0) {
        jpull_kind_t kind = icash_doc_next(reader);
        if (kind == JP_ERROR || kind == JP_END) return false;
        if (opens(kind)) depth++;
        if (closes(kind)) depth--;
    }
    return true;
}

uint8_t icash_doc_key_index(const jpull_tok_t *token, const char *const *keys, uint8_t count) {
    if (token->overlong) return count;
    for (uint8_t index = 0; index < count; index++) {
        if (icash_doc_text_is(token->text, keys[index])) return index;
    }
    return count;
}

static bool scalar_text(const icash_doc_reader *reader, jpull_kind_t kind, core_str_t *text) {
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->token.overlong) return false;
    *text = reader->token.text;
    return true;
}

bool icash_doc_u32(const icash_doc_reader *reader, jpull_kind_t kind, bool zero_ok, uint32_t *value) {
    core_str_t text;
    uint32_t parsed;
    if (kind == JP_NULL && zero_ok) {
        *value = 0;
        return true;
    }
    if (!scalar_text(reader, kind, &text) || !icash_text_digits(text, &parsed)) return false;
    if (!zero_ok && parsed == 0) return false;
    *value = parsed;
    return true;
}

bool icash_doc_cents(const icash_doc_reader *reader, jpull_kind_t kind, int64_t *cents) {
    core_str_t text;
    return scalar_text(reader, kind, &text) && icash_text_cents(text, cents);
}

bool icash_doc_units(const icash_doc_reader *reader, jpull_kind_t kind, int64_t *units) {
    core_str_t text;
    return scalar_text(reader, kind, &text) && icash_text_units(text, units);
}

bool icash_doc_string(const icash_doc_reader *reader, jpull_kind_t kind, core_str_t *text) {
    if (kind != JP_STRING || reader->token.overlong) return false;
    *text = reader->token.text;
    return true;
}

bool icash_doc_blank(const icash_doc_reader *reader, jpull_kind_t kind) {
    if (kind == JP_NULL) return true;
    return kind == JP_STRING && !reader->token.overlong && reader->token.text.len == 0;
}

bool icash_doc_zero(const icash_doc_reader *reader, jpull_kind_t kind) {
    core_str_t text;
    return scalar_text(reader, kind, &text) && icash_doc_text_is(text, "0");
}
