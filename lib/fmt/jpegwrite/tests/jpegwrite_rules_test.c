#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jpeghead/jpeghead.h"
#include "lib/fmt/jpegwrite/jpegwrite.h"
#include "lib/fmt/jpegwrite/tests/jpegwrite_decoder.h"

static jpegwrite_work_t jpegwrite_rules_work;
static jpegwrite_work_t jpegwrite_rules_work_alt;
static jpegwrite_dec_state_t jpegwrite_rules_dec;
static uint8_t jpegwrite_rules_out[65536];
static uint8_t jpegwrite_rules_alt[65536];
static uint8_t jpegwrite_rules_rgb[64 * 3];
static uint8_t jpegwrite_rules_decoded[64 * 3];

static const uint8_t JPEGWRITE_RULES_BASE_LUMA[64] = {
    16u, 11u, 10u, 16u, 24u, 40u, 51u, 61u,
    12u, 12u, 14u, 19u, 26u, 58u, 60u, 55u,
    14u, 13u, 16u, 24u, 40u, 57u, 69u, 56u,
    14u, 17u, 22u, 29u, 51u, 87u, 80u, 62u,
    18u, 22u, 37u, 56u, 68u, 109u, 103u, 77u,
    24u, 35u, 55u, 64u, 81u, 104u, 113u, 92u,
    49u, 64u, 78u, 87u, 103u, 121u, 120u, 101u,
    72u, 92u, 95u, 98u, 112u, 100u, 103u, 99u
};

static const uint8_t JPEGWRITE_RULES_BASE_CHROMA[64] = {
    17u, 18u, 24u, 47u, 99u, 99u, 99u, 99u,
    18u, 21u, 26u, 66u, 99u, 99u, 99u, 99u,
    24u, 26u, 56u, 99u, 99u, 99u, 99u, 99u,
    47u, 66u, 99u, 99u, 99u, 99u, 99u, 99u,
    99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u,
    99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u,
    99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u,
    99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u
};

static const uint8_t JPEGWRITE_RULES_APP0[14] = {
    'J', 'F', 'I', 'F', 0x00u, 0x01u, 0x01u, 0x00u,
    0x00u, 0x01u, 0x00u, 0x01u, 0x00u, 0x00u
};

static const uint8_t JPEGWRITE_RULES_MARKERS[7] = {
    0xD8u, 0xE0u, 0xDBu, 0xC0u, 0xC4u, 0xDAu, 0xD9u
};

static const uint8_t JPEGWRITE_RULES_SOF0_COMP[10] = {
    0x03u, 0x01u, 0x11u, 0x00u, 0x02u, 0x11u, 0x01u, 0x03u, 0x11u, 0x01u
};

static const uint8_t JPEGWRITE_RULES_DHT_DC_LUMA[16] = {
    0u, 1u, 5u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u
};

static const uint8_t JPEGWRITE_RULES_DHT_DC_CHROMA[16] = {
    0u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 0u, 0u, 0u, 0u
};

static const uint8_t JPEGWRITE_RULES_DHT_AC_LUMA[16] = {
    0u, 2u, 1u, 3u, 3u, 2u, 4u, 3u, 5u, 5u, 4u, 4u, 0u, 0u, 1u, 0x7du
};

static const uint8_t JPEGWRITE_RULES_DHT_AC_CHROMA[16] = {
    0u, 2u, 1u, 2u, 4u, 4u, 3u, 4u, 7u, 5u, 4u, 4u, 0u, 1u, 2u, 0x77u
};

static const uint8_t JPEGWRITE_RULES_DHT_DC_SYMS[12] = {
    0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u
};

static const uint8_t JPEGWRITE_RULES_DHT_AC_LUMA_SYMS[162] = {
    0x01u, 0x02u, 0x03u, 0x00u, 0x04u, 0x11u, 0x05u, 0x12u,
    0x21u, 0x31u, 0x41u, 0x06u, 0x13u, 0x51u, 0x61u, 0x07u,
    0x22u, 0x71u, 0x14u, 0x32u, 0x81u, 0x91u, 0xa1u, 0x08u,
    0x23u, 0x42u, 0xb1u, 0xc1u, 0x15u, 0x52u, 0xd1u, 0xf0u,
    0x24u, 0x33u, 0x62u, 0x72u, 0x82u, 0x09u, 0x0au, 0x16u,
    0x17u, 0x18u, 0x19u, 0x1au, 0x25u, 0x26u, 0x27u, 0x28u,
    0x29u, 0x2au, 0x34u, 0x35u, 0x36u, 0x37u, 0x38u, 0x39u,
    0x3au, 0x43u, 0x44u, 0x45u, 0x46u, 0x47u, 0x48u, 0x49u,
    0x4au, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u, 0x58u, 0x59u,
    0x5au, 0x63u, 0x64u, 0x65u, 0x66u, 0x67u, 0x68u, 0x69u,
    0x6au, 0x73u, 0x74u, 0x75u, 0x76u, 0x77u, 0x78u, 0x79u,
    0x7au, 0x83u, 0x84u, 0x85u, 0x86u, 0x87u, 0x88u, 0x89u,
    0x8au, 0x92u, 0x93u, 0x94u, 0x95u, 0x96u, 0x97u, 0x98u,
    0x99u, 0x9au, 0xa2u, 0xa3u, 0xa4u, 0xa5u, 0xa6u, 0xa7u,
    0xa8u, 0xa9u, 0xaau, 0xb2u, 0xb3u, 0xb4u, 0xb5u, 0xb6u,
    0xb7u, 0xb8u, 0xb9u, 0xbau, 0xc2u, 0xc3u, 0xc4u, 0xc5u,
    0xc6u, 0xc7u, 0xc8u, 0xc9u, 0xcau, 0xd2u, 0xd3u, 0xd4u,
    0xd5u, 0xd6u, 0xd7u, 0xd8u, 0xd9u, 0xdau, 0xe1u, 0xe2u,
    0xe3u, 0xe4u, 0xe5u, 0xe6u, 0xe7u, 0xe8u, 0xe9u, 0xeau,
    0xf1u, 0xf2u, 0xf3u, 0xf4u, 0xf5u, 0xf6u, 0xf7u, 0xf8u,
    0xf9u, 0xfau
};

static const uint8_t JPEGWRITE_RULES_DHT_AC_CHROMA_SYMS[162] = {
    0x00u, 0x01u, 0x02u, 0x03u, 0x11u, 0x04u, 0x05u, 0x21u,
    0x31u, 0x06u, 0x12u, 0x41u, 0x51u, 0x07u, 0x61u, 0x71u,
    0x13u, 0x22u, 0x32u, 0x81u, 0x08u, 0x14u, 0x42u, 0x91u,
    0xa1u, 0xb1u, 0xc1u, 0x09u, 0x23u, 0x33u, 0x52u, 0xf0u,
    0x15u, 0x62u, 0x72u, 0xd1u, 0x0au, 0x16u, 0x24u, 0x34u,
    0xe1u, 0x25u, 0xf1u, 0x17u, 0x18u, 0x19u, 0x1au, 0x26u,
    0x27u, 0x28u, 0x29u, 0x2au, 0x35u, 0x36u, 0x37u, 0x38u,
    0x39u, 0x3au, 0x43u, 0x44u, 0x45u, 0x46u, 0x47u, 0x48u,
    0x49u, 0x4au, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u, 0x58u,
    0x59u, 0x5au, 0x63u, 0x64u, 0x65u, 0x66u, 0x67u, 0x68u,
    0x69u, 0x6au, 0x73u, 0x74u, 0x75u, 0x76u, 0x77u, 0x78u,
    0x79u, 0x7au, 0x82u, 0x83u, 0x84u, 0x85u, 0x86u, 0x87u,
    0x88u, 0x89u, 0x8au, 0x92u, 0x93u, 0x94u, 0x95u, 0x96u,
    0x97u, 0x98u, 0x99u, 0x9au, 0xa2u, 0xa3u, 0xa4u, 0xa5u,
    0xa6u, 0xa7u, 0xa8u, 0xa9u, 0xaau, 0xb2u, 0xb3u, 0xb4u,
    0xb5u, 0xb6u, 0xb7u, 0xb8u, 0xb9u, 0xbau, 0xc2u, 0xc3u,
    0xc4u, 0xc5u, 0xc6u, 0xc7u, 0xc8u, 0xc9u, 0xcau, 0xd2u,
    0xd3u, 0xd4u, 0xd5u, 0xd6u, 0xd7u, 0xd8u, 0xd9u, 0xdau,
    0xe2u, 0xe3u, 0xe4u, 0xe5u, 0xe6u, 0xe7u, 0xe8u, 0xe9u,
    0xeau, 0xf2u, 0xf3u, 0xf4u, 0xf5u, 0xf6u, 0xf7u, 0xf8u,
    0xf9u, 0xfau
};

static size_t jpegwrite_rules_encode_solid(ctest_t *test, uint32_t quality,
                                           const uint8_t color[3]) {
    for (uint32_t idx = 0u; idx < 64u; idx++) {
        jpegwrite_rules_rgb[idx * 3u] = color[0];
        jpegwrite_rules_rgb[(idx * 3u) + 1u] = color[1];
        jpegwrite_rules_rgb[(idx * 3u) + 2u] = color[2];
    }
    jpegwrite_request_t req = {8u, 8u, quality, jpegwrite_rules_out, sizeof jpegwrite_rules_out};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_rules_work, &req), 0);
    for (uint32_t row = 0u; row < 8u; row++) {
        CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_rules_work, jpegwrite_rules_rgb + (row * 24u)),
                     0);
    }
    size_t length = 0u;
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_rules_work, &length), 0);
    return length;
}

static uint8_t jpegwrite_rules_expected_q(uint8_t base_val, uint32_t quality) {
    uint32_t scale = (quality < 50u) ? (5000u / quality) : (200u - (2u * quality));
    uint32_t val = (((uint32_t)base_val * scale) + 50u) / 100u;
    if (val < 1u) {
        return 1u;
    }
    if (val > 255u) {
        return 255u;
    }
    return (uint8_t)val;
}

static void jpegwrite_rules_constants_pinned(ctest_t *test) {
    CHECK_EQ_I64(test, JPEGWRITE_WIDTH_MIN, 1);
    CHECK_EQ_I64(test, JPEGWRITE_WIDTH_MAX, 4096);
    CHECK_EQ_I64(test, JPEGWRITE_HEIGHT_MIN, 1);
    CHECK_EQ_I64(test, JPEGWRITE_HEIGHT_MAX, 4096);
    CHECK_EQ_I64(test, JPEGWRITE_QUALITY_MIN, 1);
    CHECK_EQ_I64(test, JPEGWRITE_QUALITY_MAX, 100);
    CHECK_EQ_I64(test, JPEGWRITE_CHANNELS, 3);
    CHECK_EQ_I64(test, JPEGWRITE_STRIP_ROWS, 8);
    CHECK_EQ_I64(test, JPEGWRITE_ROW_BYTES_MAX, 12288);
    CHECK_EQ_I64(test, JPEGWRITE_QUANT_VALUES, 64);
    CHECK_EQ_I64(test, JPEGWRITE_OK, 0);
    CHECK_EQ_I64(test, JPEGWRITE_ARG, 1);
    CHECK_EQ_I64(test, JPEGWRITE_BAD_WIDTH, 2);
    CHECK_EQ_I64(test, JPEGWRITE_BAD_HEIGHT, 3);
    CHECK_EQ_I64(test, JPEGWRITE_BAD_QUALITY, 4);
    CHECK_EQ_I64(test, JPEGWRITE_BUFFER_TOO_SMALL, 5);
    CHECK_EQ_I64(test, JPEGWRITE_NOT_STARTED, 6);
    CHECK_EQ_I64(test, JPEGWRITE_MISSING_ROWS, 7);
    CHECK_EQ_I64(test, JPEGWRITE_EXTRA_ROW, 8);
    CHECK_EQ_I64(test, JPEGWRITE_FINISHED, 9);
    CHECK(test, sizeof(jpegwrite_work_t) <= 98600u);
    CHECK(test, sizeof(jpegwrite_work_t) >= 98432u);
}

static void jpegwrite_rules_check_dht(ctest_t *test) {
    CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.huff[0].counts, 16u,
                 JPEGWRITE_RULES_DHT_DC_LUMA, 16u);
    CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.huff[1].counts, 16u,
                 JPEGWRITE_RULES_DHT_DC_CHROMA, 16u);
    CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.huff[2].counts, 16u,
                 JPEGWRITE_RULES_DHT_AC_LUMA, 16u);
    CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.huff[3].counts, 16u,
                 JPEGWRITE_RULES_DHT_AC_CHROMA, 16u);
    CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.huff[0].symbols,
                 jpegwrite_rules_dec.stats.huff[0].symbol_count,
                 JPEGWRITE_RULES_DHT_DC_SYMS, 12u);
    CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.huff[1].symbols,
                 jpegwrite_rules_dec.stats.huff[1].symbol_count,
                 JPEGWRITE_RULES_DHT_DC_SYMS, 12u);
    CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.huff[2].symbols,
                 jpegwrite_rules_dec.stats.huff[2].symbol_count,
                 JPEGWRITE_RULES_DHT_AC_LUMA_SYMS, 162u);
    CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.huff[3].symbols,
                 jpegwrite_rules_dec.stats.huff[3].symbol_count,
                 JPEGWRITE_RULES_DHT_AC_CHROMA_SYMS, 162u);
}

static void jpegwrite_rules_header_layout(ctest_t *test) {
    static const uint8_t gray[3] = {120u, 140u, 160u};
    size_t length = jpegwrite_rules_encode_solid(test, 50u, gray);
    jpeghead_info_t info;
    CHECK_EQ_I64(test, jpeghead_read(jpegwrite_rules_out, length, &info), 0);
    CHECK_EQ_U64(test, info.width, 8u);
    CHECK_EQ_U64(test, info.height, 8u);
    CHECK(test, !info.progressive);
    CHECK_EQ_U64(test, jpegwrite_dec_decode(&jpegwrite_rules_dec, jpegwrite_rules_out,
                                            length, jpegwrite_rules_decoded), 0u);
    CHECK_EQ_U64(test, jpegwrite_rules_dec.stats.marker_count, 7u);
    CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.marker_order, 7u, JPEGWRITE_RULES_MARKERS, 7u);
    CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.app0, 14u, JPEGWRITE_RULES_APP0, 14u);
    CHECK_EQ_U64(test, jpegwrite_rules_dec.stats.sof0_precision, 8u);
    CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.sof0_components, 10u,
                 JPEGWRITE_RULES_SOF0_COMP, 10u);
    jpegwrite_rules_check_dht(test);
}

static void jpegwrite_rules_quality_scaling(ctest_t *test) {
    static const uint32_t qualities[7] = {1u, 25u, 49u, 50u, 75u, 92u, 100u};
    static const uint8_t sample[3] = {100u, 110u, 120u};
    for (uint32_t qidx = 0u; qidx < 7u; qidx++) {
        uint32_t qual = qualities[qidx];
        size_t length = jpegwrite_rules_encode_solid(test, qual, sample);
        CHECK_EQ_U64(test, jpegwrite_dec_decode(&jpegwrite_rules_dec, jpegwrite_rules_out,
                                                length, jpegwrite_rules_decoded), 0u);
        uint8_t exp_luma[64];
        uint8_t exp_chroma[64];
        for (uint32_t idx = 0u; idx < 64u; idx++) {
            exp_luma[idx] = jpegwrite_rules_expected_q(JPEGWRITE_RULES_BASE_LUMA[idx], qual);
            exp_chroma[idx] = jpegwrite_rules_expected_q(JPEGWRITE_RULES_BASE_CHROMA[idx], qual);
        }
        CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.quant_tables[0], 64u, exp_luma, 64u);
        CHECK_EQ_MEM(test, jpegwrite_rules_dec.stats.quant_tables[1], 64u, exp_chroma, 64u);
    }
}

static int32_t jpegwrite_rules_abs_diff(uint8_t first, uint8_t second) {
    int32_t diff = (int32_t)first - (int32_t)second;
    return (diff < 0) ? -diff : diff;
}

static void jpegwrite_rules_color_primaries(ctest_t *test) {
    static const uint8_t colors[8][3] = {
        {0u, 0u, 0u}, {255u, 255u, 255u}, {255u, 0u, 0u}, {0u, 255u, 0u},
        {0u, 0u, 255u}, {255u, 255u, 0u}, {0u, 255u, 255u}, {255u, 0u, 255u}
    };
    int32_t max_diff = 0;
    for (uint32_t cidx = 0u; cidx < 8u; cidx++) {
        size_t length = jpegwrite_rules_encode_solid(test, 100u, colors[cidx]);
        CHECK_EQ_U64(test, jpegwrite_dec_decode(&jpegwrite_rules_dec, jpegwrite_rules_out,
                                                length, jpegwrite_rules_decoded), 0u);
        for (uint32_t chan = 0u; chan < 3u; chan++) {
            int32_t diff = jpegwrite_rules_abs_diff(jpegwrite_rules_decoded[chan],
                                                    colors[cidx][chan]);
            if (diff > max_diff) {
                max_diff = diff;
            }
        }
    }
    CHECK(test, max_diff <= 2);
}

static void jpegwrite_rules_bt601_dc_exact(ctest_t *test) {
    static const uint8_t mid[3] = {100u, 150u, 200u};
    static const uint8_t pure_red[3] = {255u, 0u, 0u};
    size_t length = jpegwrite_rules_encode_solid(test, 100u, mid);
    CHECK_EQ_U64(test, jpegwrite_dec_decode(&jpegwrite_rules_dec, jpegwrite_rules_out,
                                            length, jpegwrite_rules_decoded), 0u);
    CHECK_EQ_U64(test, jpegwrite_rules_decoded[0], 100u);
    CHECK_EQ_U64(test, jpegwrite_rules_decoded[1], 150u);
    CHECK_EQ_U64(test, jpegwrite_rules_decoded[2], 199u);
    length = jpegwrite_rules_encode_solid(test, 100u, pure_red);
    CHECK_EQ_U64(test, jpegwrite_dec_decode(&jpegwrite_rules_dec, jpegwrite_rules_out,
                                            length, jpegwrite_rules_decoded), 0u);
    CHECK(test, jpegwrite_rules_decoded[0] >= 253u);
    CHECK(test, jpegwrite_rules_decoded[1] <= 2u);
    CHECK(test, jpegwrite_rules_decoded[2] <= 2u);
}

static void jpegwrite_rules_reuse_deterministic(ctest_t *test) {
    static const uint8_t tone[3] = {12u, 200u, 90u};
    size_t len_one = jpegwrite_rules_encode_solid(test, 80u, tone);
    memcpy(jpegwrite_rules_alt, jpegwrite_rules_out, len_one);
    jpegwrite_request_t bad_req = {8u, 8u, 80u, jpegwrite_rules_out, 10u};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_rules_work, &bad_req), 5);
    size_t len_two = jpegwrite_rules_encode_solid(test, 80u, tone);
    CHECK_EQ_MEM(test, jpegwrite_rules_out, len_two, jpegwrite_rules_alt, len_one);
    jpegwrite_request_t req_alt = {8u, 8u, 80u, jpegwrite_rules_alt, sizeof jpegwrite_rules_alt};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_rules_work_alt, &req_alt), 0);
    for (uint32_t row = 0u; row < 8u; row++) {
        CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_rules_work_alt,
                                         jpegwrite_rules_rgb + (row * 24u)), 0);
    }
    size_t len_three = 0u;
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_rules_work_alt, &len_three), 0);
    CHECK_EQ_MEM(test, jpegwrite_rules_out, len_two, jpegwrite_rules_alt, len_three);
}

CTEST_SUITE("jpegwrite_rules",
    {"constants_pinned", jpegwrite_rules_constants_pinned},
    {"header_layout", jpegwrite_rules_header_layout},
    {"quality_scaling", jpegwrite_rules_quality_scaling},
    {"color_primaries", jpegwrite_rules_color_primaries},
    {"bt601_dc_exact", jpegwrite_rules_bt601_dc_exact},
    {"reuse_deterministic", jpegwrite_rules_reuse_deterministic}
)
