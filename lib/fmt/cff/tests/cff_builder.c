#include "lib/fmt/cff/tests/cff_builder.h"

#include <limits.h>
#include <string.h>

typedef struct cff_dict_patches_t {
    size_t cs_patch;
    size_t priv_size_patch;
    size_t priv_off_patch;
} cff_dict_patches_t;

static const uint8_t CFF_DEFAULT_NAME[1] = {'F'};

static uint8_t cff_buf_u8(cff_buf_t *buf, uint32_t value) {
    if (value > UINT8_MAX) {
        buf->overflow = true;
        return 0u;
    }
    uint8_t narrowed = 0u;
    memcpy(&narrowed, &value, sizeof narrowed);
    return narrowed;
}

static uint16_t cff_buf_to_u16(cff_buf_t *buf, uint32_t value) {
    if (value > UINT16_MAX) {
        buf->overflow = true;
        return 0u;
    }
    uint16_t narrowed = 0u;
    memcpy(&narrowed, &value, sizeof narrowed);
    return narrowed;
}

static uint32_t cff_buf_to_u32(cff_buf_t *buf, size_t value) {
    if (value > UINT32_MAX) {
        buf->overflow = true;
        return 0u;
    }
    uint32_t narrowed = 0u;
    memcpy(&narrowed, &value, sizeof narrowed);
    return narrowed;
}

void cff_buf_init(cff_buf_t *buf, uint8_t *storage, size_t capacity) {
    buf->bytes = storage;
    buf->capacity = capacity;
    buf->length = 0u;
    buf->overflow = false;
}

void cff_buf_byte(cff_buf_t *buf, uint8_t value) {
    if (buf->length >= buf->capacity) {
        buf->overflow = true;
        return;
    }
    buf->bytes[buf->length] = value;
    buf->length += 1u;
}

void cff_buf_bytes(cff_buf_t *buf, const uint8_t *data, size_t length) {
    if (length == 0u) {
        return;
    }
    if (length > buf->capacity - buf->length) {
        buf->overflow = true;
        return;
    }
    memcpy(buf->bytes + buf->length, data, length);
    buf->length += length;
}

void cff_buf_u16_be(cff_buf_t *buf, uint16_t value) {
    uint32_t wide = (uint32_t)value;
    cff_buf_byte(buf, cff_buf_u8(buf, (wide >> 8u) & 0xFFu));
    cff_buf_byte(buf, cff_buf_u8(buf, wide & 0xFFu));
}

void cff_buf_u32_be(cff_buf_t *buf, uint32_t value) {
    cff_buf_byte(buf, cff_buf_u8(buf, (value >> 24u) & 0xFFu));
    cff_buf_byte(buf, cff_buf_u8(buf, (value >> 16u) & 0xFFu));
    cff_buf_byte(buf, cff_buf_u8(buf, (value >> 8u) & 0xFFu));
    cff_buf_byte(buf, cff_buf_u8(buf, value & 0xFFu));
}

void cff_buf_off_be(cff_buf_t *buf, uint32_t value, uint8_t off_size) {
    for (uint8_t step = off_size; step > 0u; step--) {
        uint32_t shift = (uint32_t)(step - 1u) * 8u;
        cff_buf_byte(buf, cff_buf_u8(buf, (value >> shift) & 0xFFu));
    }
}

void cff_buf_patch_u32_be(cff_buf_t *buf, size_t pos, uint32_t value) {
    if (pos > buf->length || buf->length - pos < 4u) {
        buf->overflow = true;
        return;
    }
    buf->bytes[pos] = cff_buf_u8(buf, (value >> 24u) & 0xFFu);
    buf->bytes[pos + 1u] = cff_buf_u8(buf, (value >> 16u) & 0xFFu);
    buf->bytes[pos + 2u] = cff_buf_u8(buf, (value >> 8u) & 0xFFu);
    buf->bytes[pos + 3u] = cff_buf_u8(buf, value & 0xFFu);
}

void cff_buf_dict_i32(cff_buf_t *buf, int32_t value) {
    cff_buf_byte(buf, 29u);
    cff_buf_u32_be(buf, (uint32_t)value);
}

void cff_buf_cs_int(cff_buf_t *buf, int32_t whole) {
    if (whole >= -107 && whole <= 107) {
        uint32_t enc = (uint32_t)(whole + 139);
        cff_buf_byte(buf, cff_buf_u8(buf, enc));
        return;
    }
    cff_buf_byte(buf, 28u);
    uint32_t raw = (uint32_t)whole;
    cff_buf_u16_be(buf, cff_buf_to_u16(buf, raw & 0xFFFFu));
}

void cff_buf_cs_fixed(cff_buf_t *buf, int32_t fixed) {
    cff_buf_byte(buf, 255u);
    cff_buf_u32_be(buf, (uint32_t)fixed);
}

void cff_buf_index(cff_buf_t *buf, const cff_bytes_t *items, size_t count, uint8_t off_size) {
    cff_buf_u16_be(buf, cff_buf_to_u16(buf, cff_buf_to_u32(buf, count)));
    if (count == 0u) {
        return;
    }
    cff_buf_byte(buf, off_size);
    uint32_t running = 1u;
    cff_buf_off_be(buf, running, off_size);
    for (size_t slot = 0; slot < count; slot++) {
        running += cff_buf_to_u32(buf, items[slot].length);
        cff_buf_off_be(buf, running, off_size);
    }
    for (size_t slot = 0; slot < count; slot++) {
        cff_buf_bytes(buf, items[slot].data, items[slot].length);
    }
}

cff_table_cfg_t cff_default_cfg(const cff_bytes_t *glyphs, size_t glyph_count) {
    cff_table_cfg_t cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.major = 1u;
    cfg.minor = 0u;
    cfg.hdr_size = 4u;
    cfg.hdr_off_size = 1u;
    cfg.idx_off_size = 1u;
    cfg.empty_private = true;
    cfg.glyphs = glyphs;
    cfg.glyph_count = glyph_count;
    return cfg;
}

static void cff_build_top_private(cff_buf_t *dict, const cff_table_cfg_t *cfg, cff_dict_patches_t *patches) {
    if (!cfg->omit_private) {
        patches->priv_size_patch = dict->length + 1u;
        cff_buf_dict_i32(dict, 0);
        patches->priv_off_patch = dict->length + 1u;
        cff_buf_dict_i32(dict, 0);
        cff_buf_byte(dict, 18u);
    }
    if (cfg->duplicate_private) {
        cff_buf_dict_i32(dict, 0);
        cff_buf_dict_i32(dict, 0);
        cff_buf_byte(dict, 18u);
    }
}

static size_t cff_build_top_dict(const cff_table_cfg_t *cfg, uint8_t *scratch, size_t cap,
                                 cff_dict_patches_t *patches) {
    cff_buf_t dict;
    cff_buf_init(&dict, scratch, cap);
    cff_buf_bytes(&dict, cfg->top_prefix.data, cfg->top_prefix.length);
    if (!cfg->omit_charstrings) {
        patches->cs_patch = dict.length + 1u;
        cff_buf_dict_i32(&dict, 0);
        cff_buf_byte(&dict, 17u);
    }
    cff_build_top_private(&dict, cfg, patches);
    return dict.overflow ? 0u : dict.length;
}

static void cff_build_header_and_names(cff_buf_t *buf, const cff_table_cfg_t *cfg) {
    cff_buf_byte(buf, cfg->major);
    cff_buf_byte(buf, cfg->minor);
    cff_buf_byte(buf, cfg->hdr_size);
    cff_buf_byte(buf, cfg->hdr_off_size);
    for (uint8_t pad = 4u; pad < cfg->hdr_size; pad++) {
        cff_buf_byte(buf, 0u);
    }
    cff_bytes_t fallback = {CFF_DEFAULT_NAME, sizeof CFF_DEFAULT_NAME};
    if (cfg->names != NULL) {
        cff_buf_index(buf, cfg->names, cfg->name_count, cfg->idx_off_size);
    } else {
        cff_buf_index(buf, &fallback, 1u, cfg->idx_off_size);
    }
}

static size_t cff_build_private_bytes(cff_buf_t *buf, const cff_table_cfg_t *cfg, size_t *subrs_patch) {
    size_t start = buf->length;
    cff_buf_bytes(buf, cfg->priv_prefix.data, cfg->priv_prefix.length);
    if (cfg->has_local_subrs) {
        *subrs_patch = buf->length + 1u;
        cff_buf_dict_i32(buf, 0);
        cff_buf_byte(buf, 19u);
    }
    return buf->length - start;
}

static void cff_build_tail(cff_buf_t *buf, const cff_table_cfg_t *cfg, size_t top_base,
                           const cff_dict_patches_t *patches) {
    size_t cs_pos = buf->length;
    cff_buf_index(buf, cfg->glyphs, cfg->glyph_count, cfg->idx_off_size);
    if (!cfg->omit_charstrings) {
        cff_buf_patch_u32_be(buf, top_base + patches->cs_patch, cff_buf_to_u32(buf, cs_pos));
    }
    if (cfg->omit_private || cfg->empty_private) {
        return;
    }
    size_t priv_pos = buf->length;
    size_t subrs_patch = 0u;
    size_t priv_size = cff_build_private_bytes(buf, cfg, &subrs_patch);
    cff_buf_patch_u32_be(buf, top_base + patches->priv_size_patch, cff_buf_to_u32(buf, priv_size));
    cff_buf_patch_u32_be(buf, top_base + patches->priv_off_patch, cff_buf_to_u32(buf, priv_pos));
    if (cfg->has_local_subrs) {
        size_t subrs_pos = buf->length;
        cff_buf_patch_u32_be(buf, subrs_patch, cff_buf_to_u32(buf, subrs_pos - priv_pos));
        cff_buf_index(buf, cfg->lsubrs, cfg->lsubr_count, cfg->idx_off_size);
    }
}

bool cff_build_table(cff_buf_t *buf, const cff_table_cfg_t *cfg) {
    uint8_t top_bytes[256];
    cff_dict_patches_t patches = {0u, 0u, 0u};
    size_t top_len = cff_build_top_dict(cfg, top_bytes, sizeof top_bytes, &patches);
    if (top_len == 0u && !(cfg->omit_charstrings && cfg->omit_private)) {
        return false;
    }
    cff_build_header_and_names(buf, cfg);
    cff_bytes_t top_item = {top_bytes, top_len};
    size_t top_base = buf->length + 3u + (size_t)cfg->idx_off_size * 2u;
    cff_buf_index(buf, &top_item, 1u, cfg->idx_off_size);
    cff_buf_index(buf, cfg->strings, cfg->string_count, cfg->idx_off_size);
    cff_buf_index(buf, cfg->gsubrs, cfg->gsubr_count, cfg->idx_off_size);
    cff_build_tail(buf, cfg, top_base, &patches);
    return !buf->overflow;
}

bool cff_build_simple_table(cff_buf_t *buf, const cff_bytes_t *glyphs, size_t glyph_count) {
    cff_table_cfg_t cfg = cff_default_cfg(glyphs, glyph_count);
    return cff_build_table(buf, &cfg);
}
