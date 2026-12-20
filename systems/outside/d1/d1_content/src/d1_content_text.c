#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/outside/d1/d1_content/src/d1_content_part.h"

static const uint16_t text_limits[D1_CONTENT_TEXTS] = {
    D1_CONTENT_DJS_MAX, D1_CONTENT_DESCRIPTION_EN_MAX, D1_CONTENT_DESCRIPTION_BG_MAX,
    D1_CONTENT_SHORT_DESCRIPTION_EN_MAX, D1_CONTENT_SHORT_DESCRIPTION_BG_MAX,
    D1_CONTENT_DRESS_CODE_MAX, D1_CONTENT_DRESS_CODE_BG_MAX};

static const uint16_t text_offsets[D1_CONTENT_TEXTS] = {
    0,
    D1_CONTENT_DJS_MAX,
    D1_CONTENT_DJS_MAX + D1_CONTENT_DESCRIPTION_EN_MAX,
    D1_CONTENT_DJS_MAX + D1_CONTENT_DESCRIPTION_EN_MAX + D1_CONTENT_DESCRIPTION_BG_MAX,
    D1_CONTENT_DJS_MAX + D1_CONTENT_DESCRIPTION_EN_MAX + D1_CONTENT_DESCRIPTION_BG_MAX +
        D1_CONTENT_SHORT_DESCRIPTION_EN_MAX,
    D1_CONTENT_DJS_MAX + D1_CONTENT_DESCRIPTION_EN_MAX + D1_CONTENT_DESCRIPTION_BG_MAX +
        D1_CONTENT_SHORT_DESCRIPTION_EN_MAX + D1_CONTENT_SHORT_DESCRIPTION_BG_MAX,
    D1_CONTENT_DJS_MAX + D1_CONTENT_DESCRIPTION_EN_MAX + D1_CONTENT_DESCRIPTION_BG_MAX +
        D1_CONTENT_SHORT_DESCRIPTION_EN_MAX + D1_CONTENT_SHORT_DESCRIPTION_BG_MAX + D1_CONTENT_DRESS_CODE_MAX};

static const uint16_t cut_bits[D1_CONTENT_TEXTS] = {1u, 2u, 4u, 8u, 16u, 32u, 64u};

_Static_assert(D1_CONTENT_DJS_MAX + D1_CONTENT_DESCRIPTION_EN_MAX + D1_CONTENT_DESCRIPTION_BG_MAX +
                       D1_CONTENT_SHORT_DESCRIPTION_EN_MAX + D1_CONTENT_SHORT_DESCRIPTION_BG_MAX +
                       D1_CONTENT_DRESS_CODE_MAX + D1_CONTENT_DRESS_CODE_BG_MAX ==
                   D1_CONTENT_TAIL_MAX,
               "content tail holds all seven text fields");

uint16_t d1_content_text_offset(uint8_t field) { return text_offsets[field]; }

uint16_t d1_content_text_limit(uint8_t field) { return text_limits[field]; }

void d1_content_mark_cut(d1_content *content, uint8_t field) {
    if (field < D1_CONTENT_TEXTS) content->cut_fields |= cut_bits[field];
}

bool d1_content_utf8_no_nul(const char *bytes, size_t length) {
    size_t position = 0;
    while (position < length) {
        size_t width = json_utf8_seq_len((const unsigned char *)bytes + position, length - position);
        if (bytes[position] == '\0' || width == 0u) return false;
        position += width;
    }
    return true;
}

size_t d1_content_utf8_prefix(const char *bytes, size_t length, size_t limit) {
    size_t position = 0;
    size_t cap = length < limit ? length : limit;
    while (position < cap) {
        size_t width = json_utf8_seq_len((const unsigned char *)bytes + position, length - position);
        if (bytes[position] == '\0' || width == 0u || position + width > cap) break;
        position += width;
    }
    return position;
}

static bool has_nul_byte(core_str_t text) {
    return text.len > 0u && memchr(text.ptr, '\0', text.len) != NULL;
}

uint16_t d1_content_u16(uint64_t value) {
    uint16_t out = 0;
    uint16_t bit = 1u;
    for (uint8_t step = 0; step < 16u; step++) {
        if ((value & bit) != 0u) out |= bit;
        if (step < 15u) bit <<= 1u;
    }
    return out;
}

uint8_t d1_content_u8(uint64_t value) {
    uint8_t out = 0;
    uint8_t bit = 1u;
    for (uint8_t step = 0; step < 8u; step++) {
        if ((value & bit) != 0u) out |= bit;
        if (step < 7u) bit <<= 1u;
    }
    return out;
}

static void store_text(d1_content *content, uint8_t field, core_str_t text) {
    uint16_t limit = d1_content_text_limit(field);
    char *dest = content->text + d1_content_text_offset(field);
    size_t kept = d1_content_utf8_prefix(text.ptr, text.len, limit);
    if (kept < text.len) d1_content_mark_cut(content, field);
    if (kept > 0u) memcpy(dest, text.ptr, kept);
    if (kept <= D1_CONTENT_DESCRIPTION_BG_MAX) content->text_len[field] = d1_content_u16(kept);
}

void d1_content_set_text_field(d1_content *content, uint8_t field, const jpull_tok_t *tok) {
    if (tok->kind == JP_NULL) return;
    if (tok->kind != JP_STRING || tok->overlong || has_nul_byte(tok->text)) {
        d1_content_mark_cut(content, field);
        return;
    }
    if (!d1_content_utf8_no_nul(tok->text.ptr, tok->text.len)) {
        d1_content_mark_cut(content, field);
        return;
    }
    store_text(content, field, tok->text);
}

bool d1_content_copy_name(const jpull_tok_t *tok, char *dest, uint8_t limit, uint8_t *length) {
    size_t kept;
    if (tok->kind != JP_STRING || tok->overlong || has_nul_byte(tok->text)) return false;
    if (!d1_content_utf8_no_nul(tok->text.ptr, tok->text.len)) return false;
    kept = d1_content_utf8_prefix(tok->text.ptr, tok->text.len, limit);
    if (kept > 0u) memcpy(dest, tok->text.ptr, kept);
    if (kept <= limit) *length = d1_content_u8(kept);
    return kept == tok->text.len;
}
