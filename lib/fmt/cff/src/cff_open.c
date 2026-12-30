#include "lib/base/core/bytes.h"
#include "lib/fmt/cff/src/cff_internal.h"

#include <string.h>

enum {
    CFF_HEADER_MIN = 4,
    CFF_MAJOR_SUPPORTED = 1,
    CFF_MINOR_SUPPORTED = 0,
    CFF_OFF_SIZE_MIN = 1,
    CFF_OFF_SIZE_MAX = 4,
    CFF_HEADER_SIZE_AT = 2,
    CFF_HEADER_OFF_SIZE_AT = 3,
    CFF_INDEX_COUNT_SIZE = 2,
    CFF_INDEX_OFF_SIZE_AT = CFF_INDEX_COUNT_SIZE,
    CFF_INDEX_OFFSETS_AT = CFF_INDEX_OFF_SIZE_AT + 1
};

static cff_rc_t cff_index_check_one(uint32_t slot, uint32_t value, uint32_t prev, size_t avail) {
    if (slot == 0u && value != 1u) {
        return CFF_BAD_INDEX;
    }
    if (slot > 0u && value < prev) {
        return CFF_BAD_INDEX;
    }
    if ((size_t)(value - 1u) > avail) {
        return CFF_BAD_INDEX;
    }
    return CFF_OK;
}

static cff_rc_t cff_index_check_offsets(const uint8_t *table, size_t length, cff_index_t *out) {
    uint32_t offset_count = out->count + 1u;
    size_t avail = length - out->data_pos;
    uint32_t prev = 0;
    for (uint32_t slot = 0; slot < offset_count; slot++) {
        size_t pos = out->offsets_pos + (size_t)slot * (size_t)out->off_size;
        uint32_t value = cff_read_offset_be(table + pos, out->off_size);
        cff_rc_t status = cff_index_check_one(slot, value, prev, avail);
        if (status != CFF_OK) {
            return status;
        }
        prev = value;
    }
    out->data_end = out->data_pos + (size_t)(prev - 1u);
    return CFF_OK;
}

static cff_rc_t cff_index_finish_header(const uint8_t *table, size_t length, size_t start, cff_index_t *out) {
    if (length - start < CFF_INDEX_OFFSETS_AT) {
        return CFF_TRUNCATED;
    }
    uint16_t count = core_load_be16(table + start);
    uint8_t off_size = table[start + CFF_INDEX_OFF_SIZE_AT];
    if (off_size < CFF_OFF_SIZE_MIN || off_size > CFF_OFF_SIZE_MAX) {
        return CFF_BAD_OFF_SIZE;
    }
    size_t offsets_pos = start + CFF_INDEX_OFFSETS_AT;
    size_t offset_bytes = (size_t)((uint32_t)count + 1u) * (size_t)off_size;
    if (length - offsets_pos < offset_bytes) {
        return CFF_TRUNCATED;
    }
    out->count = (uint32_t)count;
    out->off_size = off_size;
    out->offsets_pos = offsets_pos;
    out->data_pos = offsets_pos + offset_bytes;
    return cff_index_check_offsets(table, length, out);
}

cff_rc_t cff_index_parse(const uint8_t *table, size_t length, size_t start, cff_index_t *out) {
    memset(out, 0, sizeof *out);
    if (start > length || length - start < CFF_INDEX_COUNT_SIZE) {
        return CFF_TRUNCATED;
    }
    uint16_t count = core_load_be16(table + start);
    if (count == 0u) {
        out->data_end = start + CFF_INDEX_COUNT_SIZE;
        return CFF_OK;
    }
    return cff_index_finish_header(table, length, start, out);
}

static cff_rc_t cff_index_bounds(const cff_face_t *face, const cff_index_t *index,
                                 const uint32_t offs[2], cff_span_t *out) {
    uint32_t start_off = offs[0];
    uint32_t end_off = offs[1];
    if (start_off < 1u || end_off < start_off) {
        return CFF_BAD_INDEX;
    }
    if ((size_t)(end_off - 1u) > face->length - index->data_pos) {
        return CFF_BAD_INDEX;
    }
    out->start = index->data_pos + (size_t)(start_off - 1u);
    out->end = index->data_pos + (size_t)(end_off - 1u);
    return CFF_OK;
}

cff_rc_t cff_index_entry(const cff_face_t *face, const cff_index_t *index, uint32_t slot, cff_span_t *out) {
    if (slot >= index->count || index->off_size < CFF_OFF_SIZE_MIN || index->off_size > CFF_OFF_SIZE_MAX) {
        return CFF_BAD_INDEX;
    }
    size_t first_pos = index->offsets_pos + (size_t)slot * (size_t)index->off_size;
    size_t second_pos = first_pos + (size_t)index->off_size;
    if (second_pos > face->length || face->length - second_pos < (size_t)index->off_size) {
        return CFF_TRUNCATED;
    }
    uint32_t offs[2] = {
        cff_read_offset_be(face->table + first_pos, index->off_size),
        cff_read_offset_be(face->table + second_pos, index->off_size)
    };
    return cff_index_bounds(face, index, offs, out);
}

static cff_rc_t cff_parse_header(const uint8_t *table, size_t length, size_t *after_header) {
    if (length < CFF_HEADER_MIN) {
        return CFF_TRUNCATED;
    }
    if (table[0] != CFF_MAJOR_SUPPORTED || table[1] != CFF_MINOR_SUPPORTED) {
        return CFF_BAD_VERSION;
    }
    if (table[CFF_HEADER_SIZE_AT] < CFF_HEADER_MIN) {
        return CFF_BAD_HEADER;
    }
    if ((size_t)table[CFF_HEADER_SIZE_AT] > length) {
        return CFF_TRUNCATED;
    }
    if (table[CFF_HEADER_OFF_SIZE_AT] < CFF_OFF_SIZE_MIN || table[CFF_HEADER_OFF_SIZE_AT] > CFF_OFF_SIZE_MAX) {
        return CFF_BAD_OFF_SIZE;
    }
    *after_header = (size_t)table[CFF_HEADER_SIZE_AT];
    return CFF_OK;
}

static bool cff_private_range_ok(const cff_face_t *face, const cff_top_info_t *top) {
    if (top->private_size == 0u) {
        return top->private_off == 0u ||
               (top->private_off >= face->payload_pos && top->private_off <= face->length);
    }
    if (top->private_off < face->payload_pos || top->private_off > face->length) {
        return false;
    }
    return top->private_size <= face->length - top->private_off;
}

static cff_rc_t cff_parse_local_subrs(cff_face_t *face, const cff_top_info_t *top, const cff_priv_info_t *priv) {
    if (!priv->has_subrs) {
        return CFF_OK;
    }
    if (priv->subrs_rel < top->private_size || priv->subrs_rel > face->length - top->private_off) {
        return CFF_BAD_OFFSET;
    }
    return cff_index_parse(face->table, face->length, top->private_off + priv->subrs_rel, &face->local_subrs);
}

static cff_rc_t cff_parse_private_section(cff_face_t *face, const cff_top_info_t *top) {
    if (!top->has_private) {
        return CFF_MISSING_PRIVATE;
    }
    if (!cff_private_range_ok(face, top)) {
        return CFF_BAD_OFFSET;
    }
    if (top->private_size == 0u) {
        return CFF_OK;
    }
    cff_span_t span = {top->private_off, top->private_off + top->private_size};
    cff_priv_info_t priv;
    memset(&priv, 0, sizeof priv);
    cff_rc_t status = cff_dict_parse_private(face->table, span, &priv);
    if (status != CFF_OK) {
        return status;
    }
    return cff_parse_local_subrs(face, top, &priv);
}

static cff_rc_t cff_parse_charstrings(cff_face_t *face, const cff_top_info_t *top) {
    if (!top->has_charstrings) {
        return CFF_MISSING_CHARSTRINGS;
    }
    if (top->charstrings_off < face->payload_pos || top->charstrings_off >= face->length) {
        return CFF_BAD_OFFSET;
    }
    cff_rc_t status = cff_index_parse(face->table, face->length, top->charstrings_off, &face->charstrings);
    if (status != CFF_OK) {
        return status;
    }
    if (face->charstrings.count == 0u) {
        return CFF_MISSING_CHARSTRINGS;
    }
    return (face->charstrings.count > CFF_GLYPHS_MAX) ? CFF_TOO_MANY_GLYPHS : CFF_OK;
}

static cff_rc_t cff_parse_font_indexes(cff_face_t *face, size_t start, cff_span_t *top_span, size_t *after_top) {
    cff_index_t names;
    cff_index_t top_dicts;
    cff_rc_t status = cff_index_parse(face->table, face->length, start, &names);
    if (status != CFF_OK) {
        return status;
    }
    if (names.count != 1u) {
        return CFF_BAD_FONT_COUNT;
    }
    status = cff_index_parse(face->table, face->length, names.data_end, &top_dicts);
    if (status != CFF_OK) {
        return status;
    }
    if (top_dicts.count != 1u) {
        return CFF_BAD_FONT_COUNT;
    }
    *after_top = top_dicts.data_end;
    return cff_index_entry(face, &top_dicts, 0u, top_span);
}

static cff_rc_t cff_parse_aux_indexes(cff_face_t *face, size_t start) {
    cff_index_t strings;
    cff_rc_t status = cff_index_parse(face->table, face->length, start, &strings);
    if (status != CFF_OK) {
        return status;
    }
    status = cff_index_parse(face->table, face->length, strings.data_end, &face->global_subrs);
    if (status != CFF_OK) {
        return status;
    }
    face->payload_pos = face->global_subrs.data_end;
    return CFF_OK;
}

static cff_rc_t cff_open_dicts(cff_face_t *face, cff_span_t top_span) {
    cff_top_info_t top;
    memset(&top, 0, sizeof top);
    cff_rc_t status = cff_dict_parse_top(face->table, top_span, &top);
    if (status != CFF_OK) {
        return status;
    }
    status = cff_parse_charstrings(face, &top);
    if (status != CFF_OK) {
        return status;
    }
    return cff_parse_private_section(face, &top);
}

static cff_rc_t cff_open_body(cff_face_t *face, size_t after_header) {
    cff_span_t top_span = {0, 0};
    size_t after_top = 0;
    cff_rc_t status = cff_parse_font_indexes(face, after_header, &top_span, &after_top);
    if (status != CFF_OK) {
        return status;
    }
    status = cff_parse_aux_indexes(face, after_top);
    if (status != CFF_OK) {
        return status;
    }
    return cff_open_dicts(face, top_span);
}

static cff_rc_t cff_open_validate(cff_face_t *face, const uint8_t *table, size_t length, size_t *after_header) {
    if (table == NULL) {
        return CFF_ARG;
    }
    if (length > CFF_TABLE_MAX) {
        return CFF_TABLE_TOO_LARGE;
    }
    cff_rc_t status = cff_parse_header(table, length, after_header);
    if (status != CFF_OK) {
        return status;
    }
    face->table = table;
    face->length = length;
    return CFF_OK;
}

cff_rc_t cff_open(cff_face_t *face, const uint8_t *table, size_t length) {
    if (face == NULL) {
        return CFF_ARG;
    }
    memset(face, 0, sizeof *face);
    size_t after_header = 0;
    cff_rc_t status = cff_open_validate(face, table, length, &after_header);
    if (status != CFF_OK) {
        return status;
    }
    status = cff_open_body(face, after_header);
    if (status != CFF_OK) {
        memset(face, 0, sizeof *face);
        return status;
    }
    face->opened = true;
    return CFF_OK;
}
