#include <string.h>

#include "lib/fmt/jpegwrite/src/jpegwrite_internal.h"

enum {
    JPEGWRITE_AC_MAX_MAG = 1023,
    JPEGWRITE_AC_RUN_LIMIT = 16,
    JPEGWRITE_AC_ZRL = 0xF0,
    JPEGWRITE_AC_EOB = 0x00,
    JPEGWRITE_AC_RUN_SHIFT = 4
};

static uint32_t jpegwrite_magnitude_bits(int32_t value, uint32_t *category) {
    uint32_t mag = (value < 0) ? (0u - (uint32_t)value) : (uint32_t)value;
    uint32_t bits = 0u;
    uint32_t shifted = mag;
    while (shifted > 0u) {
        bits += 1u;
        shifted >>= 1u;
    }
    *category = bits;
    if (value < 0) {
        return ((1u << bits) - 1u) - mag;
    }
    return mag;
}

static bool jpegwrite_emit_huff(jpegwrite_work_t *work, jpegwrite_huff_code_t code) {
    return jpegwrite_emit_bits(work, code.bits, code.length);
}

static bool jpegwrite_encode_dc(jpegwrite_work_t *work, int32_t dc_value, uint32_t channel) {
    int32_t diff = dc_value - work->dc_prev[channel];
    uint32_t category = 0u;
    uint32_t mag_bits = jpegwrite_magnitude_bits(diff, &category);
    bool is_chroma = channel != JPEGWRITE_COLOR_LUMA;
    work->dc_prev[channel] = dc_value;
    if (!jpegwrite_emit_huff(work, jpegwrite_dc_code(is_chroma, category))) {
        return false;
    }
    if (category == 0u) {
        return true;
    }
    return jpegwrite_emit_bits(work, mag_bits, category);
}

static int32_t jpegwrite_clamp_ac(int32_t value) {
    if (value < -JPEGWRITE_AC_MAX_MAG) {
        return -JPEGWRITE_AC_MAX_MAG;
    }
    if (value > JPEGWRITE_AC_MAX_MAG) {
        return JPEGWRITE_AC_MAX_MAG;
    }
    return value;
}

static bool jpegwrite_emit_ac_coeff(jpegwrite_work_t *work, bool is_chroma,
                                    uint32_t zero_run, int32_t value) {
    while (zero_run >= JPEGWRITE_AC_RUN_LIMIT) {
        if (!jpegwrite_emit_huff(work, jpegwrite_ac_code(is_chroma, JPEGWRITE_AC_ZRL))) {
            return false;
        }
        zero_run -= JPEGWRITE_AC_RUN_LIMIT;
    }
    uint32_t category = 0u;
    uint32_t mag_bits = jpegwrite_magnitude_bits(value, &category);
    uint32_t symbol = (zero_run << JPEGWRITE_AC_RUN_SHIFT) | category;
    if (!jpegwrite_emit_huff(work, jpegwrite_ac_code(is_chroma, symbol))) {
        return false;
    }
    return jpegwrite_emit_bits(work, mag_bits, category);
}

static bool jpegwrite_encode_ac(jpegwrite_work_t *work,
                                const int32_t block[JPEGWRITE_BLOCK_VALUES], bool is_chroma) {
    const uint8_t *zigzag = jpegwrite_zigzag_table();
    uint32_t zero_run = 0u;
    for (uint32_t index = 1u; index < JPEGWRITE_BLOCK_VALUES; index++) {
        int32_t coeff = jpegwrite_clamp_ac(block[zigzag[index]]);
        if (coeff == 0) {
            zero_run += 1u;
            continue;
        }
        if (!jpegwrite_emit_ac_coeff(work, is_chroma, zero_run, coeff)) {
            return false;
        }
        zero_run = 0u;
    }
    if (zero_run > 0u) {
        return jpegwrite_emit_huff(work, jpegwrite_ac_code(is_chroma, JPEGWRITE_AC_EOB));
    }
    return true;
}

static bool jpegwrite_encode_block(jpegwrite_work_t *work, jpegwrite_block_pos_t pos) {
    int32_t block[JPEGWRITE_BLOCK_VALUES];
    bool is_chroma = pos.channel != JPEGWRITE_COLOR_LUMA;
    const uint8_t *quant = is_chroma ? work->quant_chroma : work->quant_luma;
    jpegwrite_fill_block(work, pos, block);
    jpegwrite_dct_quantize(block, quant);
    if (!jpegwrite_encode_dc(work, block[0], pos.channel)) {
        return false;
    }
    return jpegwrite_encode_ac(work, block, is_chroma);
}

static bool jpegwrite_flush_strip(jpegwrite_work_t *work) {
    for (uint32_t base_col = 0u; base_col < work->width; base_col += JPEGWRITE_BLOCK_SIDE) {
        for (uint32_t channel = 0u; channel < JPEGWRITE_CHANNELS; channel++) {
            jpegwrite_block_pos_t pos = {base_col, channel};
            if (!jpegwrite_encode_block(work, pos)) {
                return false;
            }
        }
    }
    work->strip_count = 0u;
    return true;
}

static void jpegwrite_reset_work(jpegwrite_work_t *work) {
    work->output = NULL;
    work->capacity = 0u;
    work->written = 0u;
    work->width = 0u;
    work->height = 0u;
    work->quality = 0u;
    work->rows_received = 0u;
    work->strip_count = 0u;
    work->bit_buffer = 0u;
    work->bit_count = 0u;
    work->dc_prev[JPEGWRITE_COLOR_LUMA] = 0;
    work->dc_prev[JPEGWRITE_COLOR_CB] = 0;
    work->dc_prev[JPEGWRITE_COLOR_CR] = 0;
    work->status = JPEGWRITE_OK;
    work->started = false;
    work->finished = false;
}

static jpegwrite_rc_t jpegwrite_validate_request(const jpegwrite_request_t *request) {
    if (request == NULL) {
        return JPEGWRITE_ARG;
    }
    if (request->width < JPEGWRITE_WIDTH_MIN || request->width > JPEGWRITE_WIDTH_MAX) {
        return JPEGWRITE_BAD_WIDTH;
    }
    if (request->height < JPEGWRITE_HEIGHT_MIN || request->height > JPEGWRITE_HEIGHT_MAX) {
        return JPEGWRITE_BAD_HEIGHT;
    }
    if (request->quality < JPEGWRITE_QUALITY_MIN || request->quality > JPEGWRITE_QUALITY_MAX) {
        return JPEGWRITE_BAD_QUALITY;
    }
    if (request->output == NULL) {
        return JPEGWRITE_ARG;
    }
    return JPEGWRITE_OK;
}

static jpegwrite_rc_t jpegwrite_set_error(jpegwrite_work_t *work, jpegwrite_rc_t code) {
    work->status = code;
    return code;
}

static void jpegwrite_apply_request(jpegwrite_work_t *work, const jpegwrite_request_t *request) {
    work->output = request->output;
    work->capacity = request->capacity;
    work->width = request->width;
    work->height = request->height;
    work->quality = request->quality;
    jpegwrite_build_quant(work->quality, work->quant_luma, work->quant_chroma);
}

jpegwrite_rc_t jpegwrite_begin(jpegwrite_work_t *work, const jpegwrite_request_t *request) {
    if (work == NULL) {
        return JPEGWRITE_ARG;
    }
    jpegwrite_reset_work(work);
    jpegwrite_rc_t status = jpegwrite_validate_request(request);
    if (status != JPEGWRITE_OK) {
        return jpegwrite_set_error(work, status);
    }
    jpegwrite_apply_request(work, request);
    if (!jpegwrite_write_headers(work)) {
        return work->status;
    }
    work->started = true;
    return JPEGWRITE_OK;
}

static jpegwrite_rc_t jpegwrite_check_row_state(jpegwrite_work_t *work, const uint8_t *rgb) {
    if (work->status != JPEGWRITE_OK) {
        return work->status;
    }
    if (!work->started) {
        return jpegwrite_set_error(work, JPEGWRITE_NOT_STARTED);
    }
    if (work->finished) {
        return jpegwrite_set_error(work, JPEGWRITE_FINISHED);
    }
    if (rgb == NULL) {
        return jpegwrite_set_error(work, JPEGWRITE_ARG);
    }
    if (work->rows_received >= work->height) {
        return jpegwrite_set_error(work, JPEGWRITE_EXTRA_ROW);
    }
    return JPEGWRITE_OK;
}

jpegwrite_rc_t jpegwrite_row(jpegwrite_work_t *work, const uint8_t *rgb) {
    if (work == NULL) {
        return JPEGWRITE_ARG;
    }
    jpegwrite_rc_t status = jpegwrite_check_row_state(work, rgb);
    if (status != JPEGWRITE_OK) {
        return status;
    }
    size_t row_bytes = (size_t)work->width * JPEGWRITE_CHANNELS;
    memcpy(work->rows[work->strip_count], rgb, row_bytes);
    work->strip_count += 1u;
    work->rows_received += 1u;
    if (work->strip_count == JPEGWRITE_STRIP_ROWS && !jpegwrite_flush_strip(work)) {
        return work->status;
    }
    return JPEGWRITE_OK;
}

static jpegwrite_rc_t jpegwrite_check_end_state(jpegwrite_work_t *work, size_t *length) {
    if (work->status != JPEGWRITE_OK) {
        return work->status;
    }
    if (length == NULL) {
        return jpegwrite_set_error(work, JPEGWRITE_ARG);
    }
    if (!work->started) {
        return jpegwrite_set_error(work, JPEGWRITE_NOT_STARTED);
    }
    if (work->finished) {
        return jpegwrite_set_error(work, JPEGWRITE_FINISHED);
    }
    if (work->rows_received < work->height) {
        return jpegwrite_set_error(work, JPEGWRITE_MISSING_ROWS);
    }
    return JPEGWRITE_OK;
}

static bool jpegwrite_finish_stream(jpegwrite_work_t *work) {
    if (work->strip_count > 0u && !jpegwrite_flush_strip(work)) {
        return false;
    }
    if (!jpegwrite_flush_bits(work)) {
        return false;
    }
    return jpegwrite_write_eoi(work);
}

jpegwrite_rc_t jpegwrite_end(jpegwrite_work_t *work, size_t *length) {
    if (length != NULL) {
        *length = 0u;
    }
    if (work == NULL) {
        return JPEGWRITE_ARG;
    }
    jpegwrite_rc_t status = jpegwrite_check_end_state(work, length);
    if (status != JPEGWRITE_OK) {
        return status;
    }
    if (!jpegwrite_finish_stream(work)) {
        return work->status;
    }
    work->finished = true;
    *length = work->written;
    return JPEGWRITE_OK;
}
