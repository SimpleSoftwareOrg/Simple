#include "lib/fmt/jpegwrite/src/jpegwrite_internal.h"

enum {
    JPEGWRITE_COLOR_BIAS = 128 * 65536,
    JPEGWRITE_COLOR_ROUND = 32768,
    JPEGWRITE_COLOR_DIV = 65536,
    JPEGWRITE_DCT_C1 = 8035,
    JPEGWRITE_DCT_C2 = 7568,
    JPEGWRITE_DCT_C3 = 6811,
    JPEGWRITE_DCT_C4 = 5793,
    JPEGWRITE_DCT_C5 = 4551,
    JPEGWRITE_DCT_C6 = 3135,
    JPEGWRITE_DCT_C7 = 1598
};

/* The shares of red, green and blue in Y, Cb and Cr, in 65536ths: JFIF gives 0.299, 0.587 and so on. */
enum {
    JPEGWRITE_LUMA_OF_RED = 19595,
    JPEGWRITE_LUMA_OF_GREEN = 38470,
    JPEGWRITE_LUMA_OF_BLUE = 7471,
    JPEGWRITE_CB_OF_RED = 11059,
    JPEGWRITE_CB_OF_GREEN = 21709,
    JPEGWRITE_CB_OF_BLUE = 32768,
    JPEGWRITE_CR_OF_RED = 32768,
    JPEGWRITE_CR_OF_GREEN = 27439,
    JPEGWRITE_CR_OF_BLUE = 5329,
    JPEGWRITE_LEVEL_SHIFT = 128
};

enum { JPEGWRITE_COEFFICIENT_MAX = 1023, JPEGWRITE_COEFFICIENT_NEGATIVE_MAX = 1024, JPEGWRITE_COEFFICIENT_BITS = 11 };

enum { JPEGWRITE_PIXEL_RED, JPEGWRITE_PIXEL_GREEN, JPEGWRITE_PIXEL_BLUE };

enum {
    JPEGWRITE_SAMPLE_0,
    JPEGWRITE_SAMPLE_1,
    JPEGWRITE_SAMPLE_2,
    JPEGWRITE_SAMPLE_3,
    JPEGWRITE_SAMPLE_4,
    JPEGWRITE_SAMPLE_5,
    JPEGWRITE_SAMPLE_6,
    JPEGWRITE_SAMPLE_7
};

enum {
    JPEGWRITE_FREQUENCY_0,
    JPEGWRITE_FREQUENCY_1,
    JPEGWRITE_FREQUENCY_2,
    JPEGWRITE_FREQUENCY_3,
    JPEGWRITE_FREQUENCY_4,
    JPEGWRITE_FREQUENCY_5,
    JPEGWRITE_FREQUENCY_6,
    JPEGWRITE_FREQUENCY_7
};

static const int64_t JPEGWRITE_DCT_SCALE_SQ = 268435456;

static int32_t jpegwrite_clamp_byte(int32_t value) {
    if (value < 0) {
        return 0;
    }
    if (value > UINT8_MAX) {
        return UINT8_MAX;
    }
    return value;
}

static int32_t jpegwrite_rgb_to_channel(const uint8_t *pixel, uint32_t channel) {
    int32_t red = pixel[JPEGWRITE_PIXEL_RED];
    int32_t green = pixel[JPEGWRITE_PIXEL_GREEN];
    int32_t blue = pixel[JPEGWRITE_PIXEL_BLUE];
    int32_t total = 0;
    if (channel == JPEGWRITE_COLOR_LUMA) {
        total = (JPEGWRITE_LUMA_OF_RED * red) + (JPEGWRITE_LUMA_OF_GREEN * green) + (JPEGWRITE_LUMA_OF_BLUE * blue)
            + JPEGWRITE_COLOR_ROUND;
    } else if (channel == JPEGWRITE_COLOR_CB) {
        total = (-JPEGWRITE_CB_OF_RED * red) - (JPEGWRITE_CB_OF_GREEN * green) + (JPEGWRITE_CB_OF_BLUE * blue)
            + JPEGWRITE_COLOR_BIAS + JPEGWRITE_COLOR_ROUND;
    } else {
        total = (JPEGWRITE_CR_OF_RED * red) - (JPEGWRITE_CR_OF_GREEN * green) - (JPEGWRITE_CR_OF_BLUE * blue)
            + JPEGWRITE_COLOR_BIAS + JPEGWRITE_COLOR_ROUND;
    }
    return jpegwrite_clamp_byte(total / JPEGWRITE_COLOR_DIV) - JPEGWRITE_LEVEL_SHIFT;
}

void jpegwrite_fill_block(const jpegwrite_work_t *work, jpegwrite_block_pos_t pos,
                          int32_t block[JPEGWRITE_BLOCK_VALUES]) {
    uint32_t last_row = work->strip_count - 1u;
    uint32_t last_col = work->width - 1u;
    for (uint32_t row = 0u; row < JPEGWRITE_BLOCK_SIDE; row++) {
        uint32_t src_row = (row < work->strip_count) ? row : last_row;
        for (uint32_t col = 0u; col < JPEGWRITE_BLOCK_SIDE; col++) {
            uint32_t wanted = pos.base_col + col;
            uint32_t src_col = (wanted < work->width) ? wanted : last_col;
            const uint8_t *pixel = &work->rows[src_row][src_col * JPEGWRITE_CHANNELS];
            block[(row * JPEGWRITE_BLOCK_SIDE) + col] =
                jpegwrite_rgb_to_channel(pixel, pos.channel);
        }
    }
}

static int32_t jpegwrite_i32_from_small_u64(uint64_t value) {
    int32_t result = 0;
    int32_t step = 1;
    for (uint32_t bit = 0u; bit < JPEGWRITE_COEFFICIENT_BITS; bit++) {
        if ((value & ((uint64_t)1u << bit)) != 0u) {
            result += step;
        }
        step += step;
    }
    return result;
}

static int32_t jpegwrite_round_div(int64_t numerator, int64_t divisor) {
    uint64_t abs_num = (numerator >= 0) ? (uint64_t)numerator : (0u - (uint64_t)numerator);
    uint64_t abs_div = (uint64_t)divisor;
    uint64_t quot = (abs_num + (abs_div >> 1)) / abs_div;
    uint64_t limit = (numerator >= 0) ? JPEGWRITE_COEFFICIENT_MAX : JPEGWRITE_COEFFICIENT_NEGATIVE_MAX;
    if (quot > limit) {
        quot = limit;
    }
    int32_t mag = jpegwrite_i32_from_small_u64(quot);
    return (numerator >= 0) ? mag : -mag;
}

static void jpegwrite_dct_col_even(const int64_t input[JPEGWRITE_BLOCK_SIDE],
                                   int64_t output[JPEGWRITE_BLOCK_SIDE]) {
    int64_t even0 = input[JPEGWRITE_SAMPLE_0] + input[JPEGWRITE_SAMPLE_7];
    int64_t even1 = input[JPEGWRITE_SAMPLE_1] + input[JPEGWRITE_SAMPLE_6];
    int64_t even2 = input[JPEGWRITE_SAMPLE_2] + input[JPEGWRITE_SAMPLE_5];
    int64_t even3 = input[JPEGWRITE_SAMPLE_3] + input[JPEGWRITE_SAMPLE_4];
    int64_t sum0 = even0 + even3;
    int64_t sum1 = even1 + even2;
    int64_t diff0 = even0 - even3;
    int64_t diff1 = even1 - even2;
    output[JPEGWRITE_FREQUENCY_0] = (sum0 + sum1) * JPEGWRITE_DCT_C4;
    output[JPEGWRITE_FREQUENCY_4] = (sum0 - sum1) * JPEGWRITE_DCT_C4;
    output[JPEGWRITE_FREQUENCY_2] = (diff0 * JPEGWRITE_DCT_C2) + (diff1 * JPEGWRITE_DCT_C6);
    output[JPEGWRITE_FREQUENCY_6] = (diff0 * JPEGWRITE_DCT_C6) - (diff1 * JPEGWRITE_DCT_C2);
}

static void jpegwrite_dct_col_odd(const int64_t input[JPEGWRITE_BLOCK_SIDE],
                                  int64_t output[JPEGWRITE_BLOCK_SIDE]) {
    int64_t odd0 = input[JPEGWRITE_SAMPLE_0] - input[JPEGWRITE_SAMPLE_7];
    int64_t odd1 = input[JPEGWRITE_SAMPLE_1] - input[JPEGWRITE_SAMPLE_6];
    int64_t odd2 = input[JPEGWRITE_SAMPLE_2] - input[JPEGWRITE_SAMPLE_5];
    int64_t odd3 = input[JPEGWRITE_SAMPLE_3] - input[JPEGWRITE_SAMPLE_4];
    output[JPEGWRITE_FREQUENCY_1] = (odd0 * JPEGWRITE_DCT_C1) + (odd1 * JPEGWRITE_DCT_C3)
        + (odd2 * JPEGWRITE_DCT_C5) + (odd3 * JPEGWRITE_DCT_C7);
    output[JPEGWRITE_FREQUENCY_3] = (odd0 * JPEGWRITE_DCT_C3) - (odd1 * JPEGWRITE_DCT_C7)
        - (odd2 * JPEGWRITE_DCT_C1) - (odd3 * JPEGWRITE_DCT_C5);
    output[JPEGWRITE_FREQUENCY_5] = (odd0 * JPEGWRITE_DCT_C5) - (odd1 * JPEGWRITE_DCT_C1)
        + (odd2 * JPEGWRITE_DCT_C7) + (odd3 * JPEGWRITE_DCT_C3);
    output[JPEGWRITE_FREQUENCY_7] = (odd0 * JPEGWRITE_DCT_C7) - (odd1 * JPEGWRITE_DCT_C5)
        + (odd2 * JPEGWRITE_DCT_C3) - (odd3 * JPEGWRITE_DCT_C1);
}

static void jpegwrite_dct_row_even(const int32_t input[JPEGWRITE_BLOCK_SIDE],
                                   int32_t output[JPEGWRITE_BLOCK_SIDE]) {
    int32_t even0 = input[JPEGWRITE_SAMPLE_0] + input[JPEGWRITE_SAMPLE_7];
    int32_t even1 = input[JPEGWRITE_SAMPLE_1] + input[JPEGWRITE_SAMPLE_6];
    int32_t even2 = input[JPEGWRITE_SAMPLE_2] + input[JPEGWRITE_SAMPLE_5];
    int32_t even3 = input[JPEGWRITE_SAMPLE_3] + input[JPEGWRITE_SAMPLE_4];
    int32_t sum0 = even0 + even3;
    int32_t sum1 = even1 + even2;
    int32_t diff0 = even0 - even3;
    int32_t diff1 = even1 - even2;
    output[JPEGWRITE_FREQUENCY_0] = (sum0 + sum1) * JPEGWRITE_DCT_C4;
    output[JPEGWRITE_FREQUENCY_4] = (sum0 - sum1) * JPEGWRITE_DCT_C4;
    output[JPEGWRITE_FREQUENCY_2] = (diff0 * JPEGWRITE_DCT_C2) + (diff1 * JPEGWRITE_DCT_C6);
    output[JPEGWRITE_FREQUENCY_6] = (diff0 * JPEGWRITE_DCT_C6) - (diff1 * JPEGWRITE_DCT_C2);
}

static void jpegwrite_dct_row_odd(const int32_t input[JPEGWRITE_BLOCK_SIDE],
                                  int32_t output[JPEGWRITE_BLOCK_SIDE]) {
    int32_t odd0 = input[JPEGWRITE_SAMPLE_0] - input[JPEGWRITE_SAMPLE_7];
    int32_t odd1 = input[JPEGWRITE_SAMPLE_1] - input[JPEGWRITE_SAMPLE_6];
    int32_t odd2 = input[JPEGWRITE_SAMPLE_2] - input[JPEGWRITE_SAMPLE_5];
    int32_t odd3 = input[JPEGWRITE_SAMPLE_3] - input[JPEGWRITE_SAMPLE_4];
    output[JPEGWRITE_FREQUENCY_1] = (odd0 * JPEGWRITE_DCT_C1) + (odd1 * JPEGWRITE_DCT_C3)
        + (odd2 * JPEGWRITE_DCT_C5) + (odd3 * JPEGWRITE_DCT_C7);
    output[JPEGWRITE_FREQUENCY_3] = (odd0 * JPEGWRITE_DCT_C3) - (odd1 * JPEGWRITE_DCT_C7)
        - (odd2 * JPEGWRITE_DCT_C1) - (odd3 * JPEGWRITE_DCT_C5);
    output[JPEGWRITE_FREQUENCY_5] = (odd0 * JPEGWRITE_DCT_C5) - (odd1 * JPEGWRITE_DCT_C1)
        + (odd2 * JPEGWRITE_DCT_C7) + (odd3 * JPEGWRITE_DCT_C3);
    output[JPEGWRITE_FREQUENCY_7] = (odd0 * JPEGWRITE_DCT_C7) - (odd1 * JPEGWRITE_DCT_C5)
        + (odd2 * JPEGWRITE_DCT_C3) - (odd3 * JPEGWRITE_DCT_C1);
}

static void jpegwrite_dct_row(int32_t values[JPEGWRITE_BLOCK_SIDE]) {
    int32_t input[JPEGWRITE_BLOCK_SIDE];
    for (uint32_t col = 0u; col < JPEGWRITE_BLOCK_SIDE; col++) {
        input[col] = values[col];
    }
    jpegwrite_dct_row_even(input, values);
    jpegwrite_dct_row_odd(input, values);
}

static void jpegwrite_dct_col(int32_t block[JPEGWRITE_BLOCK_VALUES],
                              const uint8_t quant[JPEGWRITE_QUANT_VALUES], uint32_t col) {
    int64_t input[JPEGWRITE_BLOCK_SIDE];
    int64_t output[JPEGWRITE_BLOCK_SIDE];
    for (uint32_t row = 0u; row < JPEGWRITE_BLOCK_SIDE; row++) {
        input[row] = block[(row * JPEGWRITE_BLOCK_SIDE) + col];
    }
    jpegwrite_dct_col_even(input, output);
    jpegwrite_dct_col_odd(input, output);
    for (uint32_t row = 0u; row < JPEGWRITE_BLOCK_SIDE; row++) {
        uint32_t index = (row * JPEGWRITE_BLOCK_SIDE) + col;
        int64_t divisor = JPEGWRITE_DCT_SCALE_SQ * (int64_t)quant[index];
        block[index] = jpegwrite_round_div(output[row], divisor);
    }
}

void jpegwrite_dct_quantize(int32_t block[JPEGWRITE_BLOCK_VALUES],
                            const uint8_t quant[JPEGWRITE_QUANT_VALUES]) {
    for (uint32_t row = 0u; row < JPEGWRITE_BLOCK_SIDE; row++) {
        jpegwrite_dct_row(&block[row * JPEGWRITE_BLOCK_SIDE]);
    }
    for (uint32_t col = 0u; col < JPEGWRITE_BLOCK_SIDE; col++) {
        jpegwrite_dct_col(block, quant, col);
    }
}
