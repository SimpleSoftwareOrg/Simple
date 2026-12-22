#include <string.h>

#include "lib/fmt/jpegwrite/tests/jpegwrite_decoder.h"

static const uint8_t JPEGWRITE_DEC_PARSE_ZIGZAG[64] = {
     0u,  1u,  8u, 16u,  9u,  2u,  3u, 10u,
    17u, 24u, 32u, 25u, 18u, 11u,  4u,  5u,
    12u, 19u, 26u, 33u, 40u, 48u, 41u, 34u,
    27u, 20u, 13u,  6u,  7u, 14u, 21u, 28u,
    35u, 42u, 49u, 56u, 57u, 50u, 43u, 36u,
    29u, 22u, 15u, 23u, 30u, 37u, 44u, 51u,
    58u, 59u, 52u, 45u, 38u, 31u, 39u, 46u,
    53u, 60u, 61u, 54u, 47u, 55u, 62u, 63u
};

static uint32_t jpegwrite_dec_be16(const uint8_t *bytes) {
    return ((uint32_t)bytes[0] << 8) | (uint32_t)bytes[1];
}

uint32_t jpegwrite_dec_record_marker(jpegwrite_dec_state_t *state, uint8_t marker) {
    if (state->stats.marker_count >= JPEGWRITE_DEC_MARKERS_MAX) {
        return JPEGWRITE_DEC_BAD_MARKER;
    }
    state->stats.marker_order[state->stats.marker_count] = marker;
    state->stats.marker_count += 1u;
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_take_segment(jpegwrite_dec_state_t *state, const uint8_t **data,
                                           size_t *seg_len) {
    if (state->length - state->position < 2u) {
        return JPEGWRITE_DEC_TRUNCATED;
    }
    uint32_t total = jpegwrite_dec_be16(state->bytes + state->position);
    if (total < 2u) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    size_t payload = total - 2u;
    size_t start = state->position + 2u;
    if (payload > state->length - start) {
        return JPEGWRITE_DEC_TRUNCATED;
    }
    *data = state->bytes + start;
    *seg_len = payload;
    state->position = start + payload;
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_parse_app0(jpegwrite_dec_state_t *state) {
    const uint8_t *data = NULL;
    size_t seg_len = 0u;
    uint32_t status = jpegwrite_dec_take_segment(state, &data, &seg_len);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    if (seg_len != 14u) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    memcpy(state->stats.app0, data, 14u);
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_parse_dqt_one(jpegwrite_dec_state_t *state, const uint8_t *data,
                                            size_t seg_len, size_t *offset) {
    if (seg_len - *offset < 65u) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    uint8_t info = data[*offset];
    *offset += 1u;
    if ((info >> 4) != 0u || (info & 0x0Fu) > 1u) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    uint32_t table_id = info & 0x0Fu;
    if (state->stats.quant_present[table_id]) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    for (uint32_t idx = 0u; idx < 64u; idx++) {
        state->stats.quant_tables[table_id][JPEGWRITE_DEC_PARSE_ZIGZAG[idx]] = data[*offset + idx];
    }
    state->stats.quant_present[table_id] = true;
    *offset += 64u;
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_parse_dqt(jpegwrite_dec_state_t *state) {
    const uint8_t *data = NULL;
    size_t seg_len = 0u;
    uint32_t status = jpegwrite_dec_take_segment(state, &data, &seg_len);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    size_t offset = 0u;
    while (offset < seg_len) {
        status = jpegwrite_dec_parse_dqt_one(state, data, seg_len, &offset);
        if (status != JPEGWRITE_DEC_OK) {
            return status;
        }
    }
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_parse_sof0_comps(jpegwrite_dec_state_t *state, const uint8_t *data) {
    if (state->stats.width < 1u || state->stats.width > 4096u) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    if (state->stats.height < 1u || state->stats.height > 4096u) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    for (uint32_t idx = 0u; idx < 3u; idx++) {
        uint8_t factor = data[7u + (idx * 3u)];
        uint8_t quant = data[8u + (idx * 3u)];
        if (factor != 0x11u || quant > 1u) {
            return JPEGWRITE_DEC_BAD_SEGMENT;
        }
        state->comp_quant[idx] = quant;
    }
    state->blocks_x = (state->stats.width + 7u) / 8u;
    state->blocks_y = (state->stats.height + 7u) / 8u;
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_parse_sof0(jpegwrite_dec_state_t *state) {
    const uint8_t *data = NULL;
    size_t seg_len = 0u;
    uint32_t status = jpegwrite_dec_take_segment(state, &data, &seg_len);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    if (seg_len != 15u || data[0] != 8u || data[5] != 3u) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    state->stats.sof0_precision = data[0];
    state->stats.height = jpegwrite_dec_be16(data + 1u);
    state->stats.width = jpegwrite_dec_be16(data + 3u);
    memcpy(state->stats.sof0_components, data + 5u, 10u);
    return jpegwrite_dec_parse_sof0_comps(state, data);
}

static uint32_t jpegwrite_dec_build_huff(jpegwrite_dec_huff_t *table) {
    int32_t code = 0;
    uint32_t offset = 0u;
    for (uint32_t bits = 1u; bits <= 16u; bits++) {
        uint32_t count = table->counts[bits - 1u];
        table->min_code[bits] = code;
        table->val_offset[bits] = offset;
        if (count == 0u) {
            table->max_code[bits] = -1;
        } else {
            table->max_code[bits] = code + (int32_t)count - 1;
            code += (int32_t)count;
            offset += count;
        }
        code <<= 1;
    }
    table->present = true;
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_huff_symbols(jpegwrite_dec_huff_t *table, const uint8_t *data,
                                           size_t avail) {
    uint32_t total = 0u;
    for (uint32_t idx = 0u; idx < 16u; idx++) {
        total += table->counts[idx];
    }
    if (total > 162u || total > avail) {
        return JPEGWRITE_DEC_BAD_HUFF;
    }
    memcpy(table->symbols, data, total);
    table->symbol_count = total;
    return jpegwrite_dec_build_huff(table);
}

static uint32_t jpegwrite_dec_parse_dht_one(jpegwrite_dec_state_t *state, const uint8_t *data,
                                            size_t seg_len, size_t *offset) {
    if (seg_len - *offset < 17u) {
        return JPEGWRITE_DEC_BAD_HUFF;
    }
    uint8_t info = data[*offset];
    uint32_t table_class = (info >> 4) & 0x0Fu;
    uint32_t table_id = info & 0x0Fu;
    if (table_class > 1u || table_id > 1u) {
        return JPEGWRITE_DEC_BAD_HUFF;
    }
    jpegwrite_dec_huff_t *table = &state->stats.huff[(table_class * 2u) + table_id];
    memcpy(table->counts, data + *offset + 1u, 16u);
    *offset += 17u;
    uint32_t status = jpegwrite_dec_huff_symbols(table, data + *offset, seg_len - *offset);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    *offset += table->symbol_count;
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_parse_dht(jpegwrite_dec_state_t *state) {
    const uint8_t *data = NULL;
    size_t seg_len = 0u;
    uint32_t status = jpegwrite_dec_take_segment(state, &data, &seg_len);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    size_t offset = 0u;
    while (offset < seg_len) {
        status = jpegwrite_dec_parse_dht_one(state, data, seg_len, &offset);
        if (status != JPEGWRITE_DEC_OK) {
            return status;
        }
    }
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_sos_comp(jpegwrite_dec_state_t *state, const uint8_t *data,
                                       uint32_t idx) {
    uint8_t ident = data[1u + (idx * 2u)];
    uint8_t selector = data[2u + (idx * 2u)];
    uint32_t dc_sel = (selector >> 4) & 0x0Fu;
    uint32_t ac_sel = selector & 0x0Fu;
    if (ident != idx + 1u || dc_sel > 1u || ac_sel > 1u) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    state->comp_dc_sel[idx] = (dc_sel == 0u) ? 0u : 1u;
    state->comp_ac_sel[idx] = (ac_sel == 0u) ? 0u : 1u;
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_parse_sos(jpegwrite_dec_state_t *state) {
    const uint8_t *data = NULL;
    size_t seg_len = 0u;
    uint32_t status = jpegwrite_dec_take_segment(state, &data, &seg_len);
    if (status != JPEGWRITE_DEC_OK || seg_len != 10u || data[0] != 3u) {
        return (status != JPEGWRITE_DEC_OK) ? status : JPEGWRITE_DEC_BAD_SEGMENT;
    }
    for (uint32_t idx = 0u; idx < 3u; idx++) {
        status = jpegwrite_dec_sos_comp(state, data, idx);
        if (status != JPEGWRITE_DEC_OK) {
            return status;
        }
    }
    if (data[7] != 0u || data[8] != 63u || data[9] != 0u) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    return JPEGWRITE_DEC_OK;
}

uint32_t jpegwrite_dec_dispatch(jpegwrite_dec_state_t *state, uint8_t marker) {
    if (marker == 0xE0u) {
        return jpegwrite_dec_parse_app0(state);
    }
    if (marker == 0xDBu) {
        return jpegwrite_dec_parse_dqt(state);
    }
    if (marker == 0xC0u) {
        return jpegwrite_dec_parse_sof0(state);
    }
    if (marker == 0xC4u) {
        return jpegwrite_dec_parse_dht(state);
    }
    return JPEGWRITE_DEC_BAD_MARKER;
}

static uint32_t jpegwrite_dec_step_header(jpegwrite_dec_state_t *state, bool *at_scan) {
    if (state->length - state->position < 2u || state->bytes[state->position] != 0xFFu) {
        return JPEGWRITE_DEC_BAD_MARKER;
    }
    uint8_t marker = state->bytes[state->position + 1u];
    state->position += 2u;
    uint32_t status = jpegwrite_dec_record_marker(state, marker);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    if (marker == 0xDAu) {
        *at_scan = true;
        return jpegwrite_dec_parse_sos(state);
    }
    return jpegwrite_dec_dispatch(state, marker);
}

uint32_t jpegwrite_dec_headers(jpegwrite_dec_state_t *state) {
    if (state->length < 2u || state->bytes[0] != 0xFFu || state->bytes[1] != 0xD8u) {
        return JPEGWRITE_DEC_BAD_MARKER;
    }
    state->position = 2u;
    uint32_t status = jpegwrite_dec_record_marker(state, 0xD8u);
    bool at_scan = false;
    while (status == JPEGWRITE_DEC_OK && !at_scan) {
        status = jpegwrite_dec_step_header(state, &at_scan);
    }
    return status;
}

uint32_t jpegwrite_dec_check_tables(const jpegwrite_dec_state_t *state) {
    if (!state->stats.quant_present[0] || !state->stats.quant_present[1]) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        if (!state->stats.huff[idx].present) {
            return JPEGWRITE_DEC_BAD_HUFF;
        }
    }
    if (state->stats.width == 0u || state->stats.height == 0u) {
        return JPEGWRITE_DEC_BAD_SEGMENT;
    }
    return JPEGWRITE_DEC_OK;
}
