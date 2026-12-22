#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jpeghead/jpeghead.h"
#include "lib/fmt/jpegwrite/jpegwrite.h"
#include "lib/fmt/jpegwrite/tests/jpegwrite_decoder.h"
#include "lib/fmt/sha256/sha256.h"

static jpegwrite_work_t jpegwrite_rt_work;
static jpegwrite_dec_state_t jpegwrite_rt_dec;
static uint8_t jpegwrite_rt_out[131072];
static uint8_t jpegwrite_rt_alt[131072];
static uint8_t jpegwrite_rt_src[200 * 120 * 3];
static uint8_t jpegwrite_rt_padded[24 * 16 * 3];
static uint8_t jpegwrite_rt_decoded[200 * 120 * 3];

static const uint8_t JPEGWRITE_RT_HASH_1X1[32] = {
    0x9bu, 0x4bu, 0x8du, 0x2bu, 0xa0u, 0x39u, 0x35u, 0xa5u,
    0x79u, 0x94u, 0xe1u, 0x2eu, 0xc0u, 0xd9u, 0xe1u, 0x32u,
    0x94u, 0x5du, 0x53u, 0xf2u, 0xe3u, 0x18u, 0x10u, 0x07u,
    0x71u, 0x69u, 0x25u, 0x9du, 0xf2u, 0x43u, 0xe1u, 0x86u
};

static const uint8_t JPEGWRITE_RT_HASH_NOISE_17X9[32] = {
    0x46u, 0x85u, 0x12u, 0xafu, 0x3du, 0x44u, 0xd3u, 0x11u,
    0xd3u, 0x79u, 0x37u, 0xd6u, 0xb6u, 0x8du, 0x06u, 0xceu,
    0x79u, 0xaau, 0xe8u, 0x1bu, 0x0eu, 0xd5u, 0x35u, 0x21u,
    0x05u, 0x51u, 0x66u, 0x98u, 0xb0u, 0x6du, 0x48u, 0x82u
};

static const uint8_t JPEGWRITE_RT_HASH_LINES_200X120[32] = {
    0x92u, 0x1fu, 0xceu, 0x4cu, 0xbeu, 0xb1u, 0xcau, 0x0fu,
    0xf4u, 0xebu, 0xc4u, 0xe6u, 0xb3u, 0x19u, 0xbeu, 0xdbu,
    0x3fu, 0xc5u, 0xa1u, 0xe5u, 0x80u, 0x5du, 0xb8u, 0xe5u,
    0x77u, 0xe7u, 0x99u, 0xd7u, 0x10u, 0x10u, 0x6du, 0x26u
};

static const uint8_t JPEGWRITE_RT_ZRL_BLOCK[8][8] = {
    {130u, 124u, 134u, 120u, 136u, 122u, 132u, 126u},
    {122u, 139u, 111u, 152u, 104u, 145u, 117u, 134u},
    {136u, 103u, 154u, 92u, 164u, 102u, 145u, 120u},
    {119u, 158u, 92u, 170u, 86u, 164u, 108u, 137u},
    {137u, 98u, 164u, 86u, 170u, 92u, 148u, 119u},
    {120u, 154u, 102u, 164u, 92u, 154u, 113u, 136u},
    {134u, 111u, 145u, 104u, 152u, 111u, 139u, 122u},
    {126u, 132u, 122u, 136u, 120u, 134u, 124u, 130u}
};

typedef struct jpegwrite_rt_spec_t {
    uint32_t width;
    uint32_t height;
    uint32_t quality;
} jpegwrite_rt_spec_t;

static size_t jpegwrite_rt_encode(ctest_t *test, const jpegwrite_rt_spec_t *spec, uint8_t *out) {
    jpegwrite_request_t req = {spec->width, spec->height, spec->quality, out, 131072u};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_rt_work, &req), 0);
    size_t row_bytes = (size_t)spec->width * 3u;
    for (uint32_t row = 0u; row < spec->height; row++) {
        CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_rt_work,
                                         jpegwrite_rt_src + ((size_t)row * row_bytes)), 0);
    }
    size_t length = 0u;
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_rt_work, &length), 0);
    return length;
}

static void jpegwrite_rt_fill_smooth(uint32_t width, uint32_t height) {
    for (uint32_t row = 0u; row < height; row++) {
        for (uint32_t col = 0u; col < width; col++) {
            size_t off = ((size_t)row * width + col) * 3u;
            jpegwrite_rt_src[off] = (uint8_t)(40u + ((col * 170u) / width));
            jpegwrite_rt_src[off + 1u] = (uint8_t)(30u + ((row * 180u) / height));
            jpegwrite_rt_src[off + 2u] = (uint8_t)(200u - (((row + col) * 140u) / (width + height)));
        }
    }
}

static int32_t jpegwrite_rt_max_error(uint32_t width, uint32_t height) {
    size_t total = (size_t)width * height * 3u;
    int32_t worst = 0;
    for (size_t idx = 0u; idx < total; idx++) {
        int32_t diff = (int32_t)jpegwrite_rt_decoded[idx] - (int32_t)jpegwrite_rt_src[idx];
        if (diff < 0) {
            diff = -diff;
        }
        if (diff > worst) {
            worst = diff;
        }
    }
    return worst;
}

static void jpegwrite_rt_smooth_q92_q100(ctest_t *test) {
    jpegwrite_rt_spec_t spec92 = {64u, 48u, 92u};
    jpegwrite_rt_spec_t spec100 = {64u, 48u, 100u};
    jpegwrite_rt_fill_smooth(64u, 48u);
    size_t len92 = jpegwrite_rt_encode(test, &spec92, jpegwrite_rt_out);
    CHECK_EQ_U64(test, jpegwrite_dec_decode(&jpegwrite_rt_dec, jpegwrite_rt_out,
                                            len92, jpegwrite_rt_decoded), 0u);
    CHECK(test, jpegwrite_rt_max_error(64u, 48u) <= 6);
    size_t len100 = jpegwrite_rt_encode(test, &spec100, jpegwrite_rt_out);
    CHECK_EQ_U64(test, jpegwrite_dec_decode(&jpegwrite_rt_dec, jpegwrite_rt_out,
                                            len100, jpegwrite_rt_decoded), 0u);
    CHECK(test, jpegwrite_rt_max_error(64u, 48u) <= 3);
}

static void jpegwrite_rt_fill_noise(uint32_t width, uint32_t height) {
    uint32_t seed = 0x12345678u;
    size_t total = (size_t)width * height * 3u;
    for (size_t idx = 0u; idx < total; idx++) {
        seed = (seed * 1664525u) + 1013904223u;
        jpegwrite_rt_src[idx] = (uint8_t)(seed >> 24);
    }
}

static void jpegwrite_rt_fill_lines_on_red(uint32_t width, uint32_t height) {
    for (uint32_t row = 0u; row < height; row++) {
        for (uint32_t col = 0u; col < width; col++) {
            size_t off = ((size_t)row * width + col) * 3u;
            bool is_line = (row == col) || (row == 30u) || (col == 100u) || ((row % 23u) == 0u);
            if (is_line) {
                jpegwrite_rt_src[off] = 255u;
                jpegwrite_rt_src[off + 1u] = 255u;
                jpegwrite_rt_src[off + 2u] = 255u;
            } else {
                jpegwrite_rt_src[off] = 220u;
                jpegwrite_rt_src[off + 1u] = 20u;
                jpegwrite_rt_src[off + 2u] = 20u;
            }
        }
    }
}

static void jpegwrite_rt_check_pinned_one(ctest_t *test, const jpegwrite_rt_spec_t *spec,
                                          size_t length, const uint8_t expected_hash[32]) {
    jpeghead_info_t info;
    CHECK_EQ_I64(test, jpeghead_read(jpegwrite_rt_out, length, &info), 0);
    CHECK_EQ_U64(test, info.width, spec->width);
    CHECK_EQ_U64(test, info.height, spec->height);
    CHECK(test, !info.progressive);
    CHECK_EQ_U64(test, jpegwrite_dec_decode(&jpegwrite_rt_dec, jpegwrite_rt_out,
                                            length, jpegwrite_rt_decoded), 0u);
    CHECK_EQ_U64(test, jpegwrite_rt_dec.stats.width, spec->width);
    CHECK_EQ_U64(test, jpegwrite_rt_dec.stats.height, spec->height);
    uint8_t digest[32];
    CHECK(test, sha256_of(jpegwrite_rt_out, length, digest));
    CHECK_EQ_MEM(test, digest, 32u, expected_hash, 32u);
}

static void jpegwrite_rt_pinned_1x1(ctest_t *test) {
    jpegwrite_rt_spec_t spec = {1u, 1u, 90u};
    jpegwrite_rt_src[0] = 64u;
    jpegwrite_rt_src[1] = 128u;
    jpegwrite_rt_src[2] = 192u;
    size_t length = jpegwrite_rt_encode(test, &spec, jpegwrite_rt_out);
    CHECK_EQ_U64(test, length, 615u);
    jpegwrite_rt_check_pinned_one(test, &spec, length, JPEGWRITE_RT_HASH_1X1);
}

static void jpegwrite_rt_pinned_noise_17x9(ctest_t *test) {
    jpegwrite_rt_spec_t spec = {17u, 9u, 75u};
    jpegwrite_rt_fill_noise(17u, 9u);
    size_t length = jpegwrite_rt_encode(test, &spec, jpegwrite_rt_out);
    CHECK_EQ_U64(test, length, 874u);
    jpegwrite_rt_check_pinned_one(test, &spec, length, JPEGWRITE_RT_HASH_NOISE_17X9);
}

static void jpegwrite_rt_pinned_lines_200x120(ctest_t *test) {
    jpegwrite_rt_spec_t spec = {200u, 120u, 92u};
    jpegwrite_rt_fill_lines_on_red(200u, 120u);
    size_t length = jpegwrite_rt_encode(test, &spec, jpegwrite_rt_out);
    CHECK_EQ_U64(test, length, 10083u);
    jpegwrite_rt_check_pinned_one(test, &spec, length, JPEGWRITE_RT_HASH_LINES_200X120);
}

static void jpegwrite_rt_edge_padding_matches(ctest_t *test) {
    jpegwrite_rt_spec_t spec = {17u, 11u, 75u};
    jpegwrite_rt_fill_noise(17u, 11u);
    size_t len_raw = jpegwrite_rt_encode(test, &spec, jpegwrite_rt_out);
    for (uint32_t row = 0u; row < 16u; row++) {
        uint32_t src_row = (row < 11u) ? row : 10u;
        for (uint32_t col = 0u; col < 24u; col++) {
            uint32_t src_col = (col < 17u) ? col : 16u;
            size_t src_off = ((size_t)src_row * 17u + src_col) * 3u;
            size_t dst_off = ((size_t)row * 24u + col) * 3u;
            memcpy(jpegwrite_rt_padded + dst_off, jpegwrite_rt_src + src_off, 3u);
        }
    }
    jpegwrite_request_t req = {24u, 16u, 75u, jpegwrite_rt_alt, sizeof jpegwrite_rt_alt};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_rt_work, &req), 0);
    for (uint32_t row = 0u; row < 16u; row++) {
        CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_rt_work,
                                         jpegwrite_rt_padded + ((size_t)row * 24u * 3u)), 0);
    }
    size_t len_pad = 0u;
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_rt_work, &len_pad), 0);
    CHECK_EQ_U64(test, len_raw, len_pad);
    CHECK_EQ_MEM(test, jpegwrite_rt_out, 159u, jpegwrite_rt_alt, 159u);
    CHECK_EQ_MEM(test, jpegwrite_rt_out + 163u, len_raw - 163u,
                 jpegwrite_rt_alt + 163u, len_pad - 163u);
}

static void jpegwrite_rt_zero_run_62_and_stuff(ctest_t *test) {
    for (uint32_t row = 0u; row < 8u; row++) {
        for (uint32_t col = 0u; col < 8u; col++) {
            uint8_t val = JPEGWRITE_RT_ZRL_BLOCK[row][col];
            size_t off = ((size_t)row * 8u + col) * 3u;
            jpegwrite_rt_src[off] = val;
            jpegwrite_rt_src[off + 1u] = val;
            jpegwrite_rt_src[off + 2u] = val;
        }
    }
    jpegwrite_rt_spec_t zrl_spec = {8u, 8u, 50u};
    size_t len_zrl = jpegwrite_rt_encode(test, &zrl_spec, jpegwrite_rt_out);
    CHECK_EQ_U64(test, jpegwrite_dec_decode(&jpegwrite_rt_dec, jpegwrite_rt_out,
                                            len_zrl, jpegwrite_rt_decoded), 0u);
    CHECK_EQ_U64(test, jpegwrite_rt_dec.stats.zero_run_62_hits, 1u);
    CHECK_EQ_U64(test, jpegwrite_rt_dec.stats.max_zero_run_before_last, 62u);
    CHECK(test, jpegwrite_rt_dec.stats.zrl_count >= 3u);
    CHECK(test, jpegwrite_rt_max_error(8u, 8u) <= 12);
    CHECK(test, jpegwrite_rt_decoded[((3u * 8u) + 3u) * 3u] > 160u);
    CHECK(test, jpegwrite_rt_decoded[((3u * 8u) + 4u) * 3u] < 96u);
    jpegwrite_rt_fill_noise(64u, 48u);
    jpegwrite_rt_spec_t noise_spec = {64u, 48u, 95u};
    size_t len_noise = jpegwrite_rt_encode(test, &noise_spec, jpegwrite_rt_out);
    CHECK_EQ_U64(test, jpegwrite_dec_decode(&jpegwrite_rt_dec, jpegwrite_rt_out,
                                            len_noise, jpegwrite_rt_decoded), 0u);
    CHECK(test, jpegwrite_rt_dec.stats.stuffed_bytes >= 1u);
}

CTEST_SUITE("jpegwrite_roundtrip",
    {"smooth_q92_q100", jpegwrite_rt_smooth_q92_q100},
    {"pinned_1x1", jpegwrite_rt_pinned_1x1},
    {"pinned_noise_17x9", jpegwrite_rt_pinned_noise_17x9},
    {"pinned_lines_200x120", jpegwrite_rt_pinned_lines_200x120},
    {"edge_padding_matches", jpegwrite_rt_edge_padding_matches},
    {"zero_run_62_and_stuff", jpegwrite_rt_zero_run_62_and_stuff}
)
