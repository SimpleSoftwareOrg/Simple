#include <string.h>

#include "lib/fmt/jpegwrite/tests/jpegwrite_decoder.h"

static const uint8_t JPEGWRITE_DEC_ZIGZAG[64] = {
     0u,  1u,  8u, 16u,  9u,  2u,  3u, 10u,
    17u, 24u, 32u, 25u, 18u, 11u,  4u,  5u,
    12u, 19u, 26u, 33u, 40u, 48u, 41u, 34u,
    27u, 20u, 13u,  6u,  7u, 14u, 21u, 28u,
    35u, 42u, 49u, 56u, 57u, 50u, 43u, 36u,
    29u, 22u, 15u, 23u, 30u, 37u, 44u, 51u,
    58u, 59u, 52u, 45u, 38u, 31u, 39u, 46u,
    53u, 60u, 61u, 54u, 47u, 55u, 62u, 63u
};

static const double JPEGWRITE_DEC_COS[8][8] = {
    {+0.353553390593274, +0.353553390593274, +0.353553390593274, +0.353553390593274,
     +0.353553390593274, +0.353553390593274, +0.353553390593274, +0.353553390593274},
    {+0.490392640201615, +0.415734806151273, +0.277785116509801, +0.097545161008064,
     -0.097545161008064, -0.277785116509801, -0.415734806151273, -0.490392640201615},
    {+0.461939766255643, +0.191341716182545, -0.191341716182545, -0.461939766255643,
     -0.461939766255643, -0.191341716182545, +0.191341716182545, +0.461939766255643},
    {+0.415734806151273, -0.097545161008064, -0.490392640201615, -0.277785116509801,
     +0.277785116509801, +0.490392640201615, +0.097545161008064, -0.415734806151273},
    {+0.353553390593274, -0.353553390593274, -0.353553390593274, +0.353553390593274,
     +0.353553390593274, -0.353553390593273, -0.353553390593274, +0.353553390593273},
    {+0.277785116509801, -0.490392640201615, +0.097545161008064, +0.415734806151273,
     -0.415734806151273, -0.097545161008064, +0.490392640201615, -0.277785116509801},
    {+0.191341716182545, -0.461939766255643, +0.461939766255643, -0.191341716182545,
     -0.191341716182545, +0.461939766255643, -0.461939766255643, +0.191341716182545},
    {+0.097545161008064, -0.277785116509801, +0.415734806151273, -0.490392640201615,
     +0.490392640201615, -0.415734806151273, +0.277785116509801, -0.097545161008064}
};

static uint32_t jpegwrite_dec_refill(jpegwrite_dec_state_t *state) {
    if (state->position >= state->length) {
        return JPEGWRITE_DEC_TRUNCATED;
    }
    uint8_t byte_val = state->bytes[state->position];
    state->position += 1u;
    if (byte_val == 0xFFu) {
        if (state->position >= state->length || state->bytes[state->position] != 0x00u) {
            return JPEGWRITE_DEC_BAD_DATA;
        }
        state->position += 1u;
        state->stats.stuffed_bytes += 1u;
    }
    state->bit_buffer = byte_val;
    state->bit_count = 8u;
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_next_bit(jpegwrite_dec_state_t *state, uint32_t *bit_out) {
    if (state->bit_count == 0u) {
        uint32_t status = jpegwrite_dec_refill(state);
        if (status != JPEGWRITE_DEC_OK) {
            return status;
        }
    }
    state->bit_count -= 1u;
    *bit_out = (state->bit_buffer >> state->bit_count) & 1u;
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_read_bits(jpegwrite_dec_state_t *state, uint32_t count,
                                        uint32_t *out_val) {
    uint32_t result = 0u;
    for (uint32_t idx = 0u; idx < count; idx++) {
        uint32_t bit = 0u;
        uint32_t status = jpegwrite_dec_next_bit(state, &bit);
        if (status != JPEGWRITE_DEC_OK) {
            return status;
        }
        result = (result << 1) | bit;
    }
    *out_val = result;
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_huff(jpegwrite_dec_state_t *state,
                                   const jpegwrite_dec_huff_t *table, uint8_t *symbol_out) {
    int32_t code = 0;
    for (uint32_t bits = 1u; bits <= 16u; bits++) {
        uint32_t next_bit = 0u;
        uint32_t status = jpegwrite_dec_next_bit(state, &next_bit);
        if (status != JPEGWRITE_DEC_OK) {
            return status;
        }
        code = (code << 1) | (int32_t)next_bit;
        if (table->max_code[bits] >= 0 && code <= table->max_code[bits]) {
            uint32_t index = table->val_offset[bits] + (uint32_t)(code - table->min_code[bits]);
            if (index >= table->symbol_count) {
                return JPEGWRITE_DEC_BAD_HUFF;
            }
            *symbol_out = table->symbols[index];
            return JPEGWRITE_DEC_OK;
        }
    }
    return JPEGWRITE_DEC_BAD_HUFF;
}

static int32_t jpegwrite_dec_extend(uint32_t bits, uint32_t size) {
    uint32_t thresh = 1u << (size - 1u);
    if (bits < thresh) {
        int32_t offset = (int32_t)((1u << size) - 1u);
        return (int32_t)bits - offset;
    }
    return (int32_t)bits;
}

static void jpegwrite_dec_note_last(jpegwrite_dec_state_t *state, uint32_t pos,
                                    uint32_t total_run) {
    if (pos == 63u) {
        if (total_run > state->stats.max_zero_run_before_last) {
            state->stats.max_zero_run_before_last = total_run;
        }
        if (total_run == 62u) {
            state->stats.zero_run_62_hits += 1u;
        }
    }
}

static uint32_t jpegwrite_dec_ac_value(jpegwrite_dec_state_t *state, uint8_t sym,
                                       uint32_t *pos, uint32_t *run_accum) {
    uint32_t run = (sym >> 4) & 0x0Fu;
    uint32_t size = sym & 0x0Fu;
    if (size == 0u || size > 10u || *pos + run >= 64u) {
        return JPEGWRITE_DEC_BAD_DATA;
    }
    *pos += run;
    uint32_t raw_bits = 0u;
    uint32_t status = jpegwrite_dec_read_bits(state, size, &raw_bits);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    state->coeffs[JPEGWRITE_DEC_ZIGZAG[*pos]] = jpegwrite_dec_extend(raw_bits, size);
    jpegwrite_dec_note_last(state, *pos, *run_accum + run);
    *run_accum = 0u;
    *pos += 1u;
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_ac_step(jpegwrite_dec_state_t *state,
                                      const jpegwrite_dec_huff_t *ac_table,
                                      uint32_t *pos, uint32_t *run_accum) {
    uint8_t sym = 0u;
    uint32_t status = jpegwrite_dec_huff(state, ac_table, &sym);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    if (sym == 0x00u) {
        *pos = 64u;
        return JPEGWRITE_DEC_OK;
    }
    if (sym == 0xF0u) {
        *pos += 16u;
        *run_accum += 16u;
        state->stats.zrl_count += 1u;
        return JPEGWRITE_DEC_OK;
    }
    return jpegwrite_dec_ac_value(state, sym, pos, run_accum);
}

static uint32_t jpegwrite_dec_ac_loop(jpegwrite_dec_state_t *state, uint32_t comp) {
    const jpegwrite_dec_huff_t *ac_table = &state->stats.huff[2u + state->comp_ac_sel[comp]];
    uint32_t pos = 1u;
    uint32_t run_accum = 0u;
    while (pos < 64u) {
        uint32_t status = jpegwrite_dec_ac_step(state, ac_table, &pos, &run_accum);
        if (status != JPEGWRITE_DEC_OK) {
            return status;
        }
    }
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_dc_value(jpegwrite_dec_state_t *state, uint8_t dc_cat,
                                       int32_t *dc_diff) {
    if (dc_cat > 11u) {
        return JPEGWRITE_DEC_BAD_DATA;
    }
    *dc_diff = 0;
    if (dc_cat == 0u) {
        return JPEGWRITE_DEC_OK;
    }
    uint32_t raw_bits = 0u;
    uint32_t status = jpegwrite_dec_read_bits(state, dc_cat, &raw_bits);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    *dc_diff = jpegwrite_dec_extend(raw_bits, dc_cat);
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_block(jpegwrite_dec_state_t *state, uint32_t comp) {
    memset(state->coeffs, 0, sizeof(state->coeffs));
    const jpegwrite_dec_huff_t *dc_table = &state->stats.huff[state->comp_dc_sel[comp]];
    uint8_t dc_cat = 0u;
    uint32_t status = jpegwrite_dec_huff(state, dc_table, &dc_cat);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    int32_t dc_diff = 0;
    status = jpegwrite_dec_dc_value(state, dc_cat, &dc_diff);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    state->dc_prev[comp] += dc_diff;
    state->coeffs[0] = state->dc_prev[comp];
    return jpegwrite_dec_ac_loop(state, comp);
}

static void jpegwrite_dec_idct_rows(jpegwrite_dec_state_t *state, const uint8_t quant[64]) {
    for (uint32_t row = 0u; row < 8u; row++) {
        for (uint32_t col = 0u; col < 8u; col++) {
            double sum = 0.0;
            for (uint32_t freq = 0u; freq < 8u; freq++) {
                uint32_t idx = (row * 8u) + freq;
                double val = (double)state->coeffs[idx] * (double)quant[idx];
                sum += val * JPEGWRITE_DEC_COS[freq][col];
            }
            state->temp[(row * 8u) + col] = sum;
        }
    }
}

static void jpegwrite_dec_idct_block(jpegwrite_dec_state_t *state, const uint8_t quant[64],
                                     double spatial[64]) {
    jpegwrite_dec_idct_rows(state, quant);
    for (uint32_t row = 0u; row < 8u; row++) {
        for (uint32_t col = 0u; col < 8u; col++) {
            double sum = 0.0;
            for (uint32_t freq = 0u; freq < 8u; freq++) {
                sum += state->temp[(freq * 8u) + col] * JPEGWRITE_DEC_COS[freq][row];
            }
            spatial[(row * 8u) + col] = sum + 128.0;
        }
    }
}

static uint8_t jpegwrite_dec_clamp_u8(double value) {
    uint8_t low = 0u;
    uint8_t step = 128u;
    while (step > 0u) {
        uint8_t cand = low + step;
        if (value >= (double)cand - 0.5) {
            low = cand;
        }
        step /= 2u;
    }
    return low;
}

static void jpegwrite_dec_store_pixel(jpegwrite_dec_state_t *state, uint32_t dst_x,
                                      uint32_t dst_y, uint32_t idx) {
    double luma = state->planes[0][idx];
    double cbv = state->planes[1][idx] - 128.0;
    double crv = state->planes[2][idx] - 128.0;
    size_t out_off = ((size_t)dst_y * state->stats.width + dst_x) * 3u;
    state->rgb_out[out_off] = jpegwrite_dec_clamp_u8(luma + (1.402 * crv));
    state->rgb_out[out_off + 1u] = jpegwrite_dec_clamp_u8(
        luma - (0.344136 * cbv) - (0.714136 * crv));
    state->rgb_out[out_off + 2u] = jpegwrite_dec_clamp_u8(luma + (1.772 * cbv));
}

static void jpegwrite_dec_store_mcu(jpegwrite_dec_state_t *state, uint32_t mcu_x, uint32_t mcu_y) {
    if (state->rgb_out == NULL) {
        return;
    }
    for (uint32_t row = 0u; row < 8u; row++) {
        uint32_t dst_y = (mcu_y * 8u) + row;
        if (dst_y >= state->stats.height) {
            continue;
        }
        for (uint32_t col = 0u; col < 8u; col++) {
            uint32_t dst_x = (mcu_x * 8u) + col;
            if (dst_x < state->stats.width) {
                jpegwrite_dec_store_pixel(state, dst_x, dst_y, (row * 8u) + col);
            }
        }
    }
}

static uint32_t jpegwrite_dec_decode_mcu(jpegwrite_dec_state_t *state, uint32_t mcu_x,
                                         uint32_t mcu_y) {
    for (uint32_t comp = 0u; comp < 3u; comp++) {
        uint32_t status = jpegwrite_dec_block(state, comp);
        if (status != JPEGWRITE_DEC_OK) {
            return status;
        }
        if (state->rgb_out != NULL) {
            jpegwrite_dec_idct_block(state, state->stats.quant_tables[state->comp_quant[comp]],
                                     state->planes[comp]);
        }
    }
    jpegwrite_dec_store_mcu(state, mcu_x, mcu_y);
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_check_eoi(jpegwrite_dec_state_t *state) {
    if (state->length - state->position < 2u) {
        return JPEGWRITE_DEC_TRUNCATED;
    }
    if (state->bytes[state->position] != 0xFFu || state->bytes[state->position + 1u] != 0xD9u) {
        return JPEGWRITE_DEC_BAD_MARKER;
    }
    state->position += 2u;
    uint32_t status = jpegwrite_dec_record_marker(state, 0xD9u);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    if (state->position != state->length) {
        return JPEGWRITE_DEC_TRAILING;
    }
    return JPEGWRITE_DEC_OK;
}

static uint32_t jpegwrite_dec_finish(jpegwrite_dec_state_t *state) {
    while (state->bit_count > 0u) {
        uint32_t bit = 0u;
        uint32_t status = jpegwrite_dec_next_bit(state, &bit);
        if (status != JPEGWRITE_DEC_OK || bit != 1u) {
            return JPEGWRITE_DEC_BAD_DATA;
        }
    }
    return jpegwrite_dec_check_eoi(state);
}

static uint32_t jpegwrite_dec_scan_mcus(jpegwrite_dec_state_t *state) {
    for (uint32_t mcu_y = 0u; mcu_y < state->blocks_y; mcu_y++) {
        for (uint32_t mcu_x = 0u; mcu_x < state->blocks_x; mcu_x++) {
            uint32_t status = jpegwrite_dec_decode_mcu(state, mcu_x, mcu_y);
            if (status != JPEGWRITE_DEC_OK) {
                return status;
            }
        }
    }
    return jpegwrite_dec_finish(state);
}

uint32_t jpegwrite_dec_decode(jpegwrite_dec_state_t *state, const uint8_t *bytes,
                              size_t length, uint8_t *rgb_out) {
    if (state == NULL || bytes == NULL) {
        return JPEGWRITE_DEC_BAD_ARG;
    }
    memset(state, 0, sizeof(*state));
    state->bytes = bytes;
    state->length = length;
    state->rgb_out = rgb_out;
    uint32_t status = jpegwrite_dec_headers(state);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    status = jpegwrite_dec_check_tables(state);
    if (status != JPEGWRITE_DEC_OK) {
        return status;
    }
    return jpegwrite_dec_scan_mcus(state);
}
