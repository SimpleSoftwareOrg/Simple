#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jpegwrite/src/jpegwrite_internal.h"

static jpegwrite_work_t jpegwrite_state_work;
static uint8_t jpegwrite_state_first[4096];
static uint8_t jpegwrite_state_again[4096];
static uint8_t jpegwrite_state_row[16 * 3];
static uint32_t jpegwrite_state_bits[256];
static uint32_t jpegwrite_state_lengths[256];

static void jpegwrite_state_expect_codes(const jpegwrite_huff_table_t *table) {
    memset(jpegwrite_state_bits, 0, sizeof jpegwrite_state_bits);
    memset(jpegwrite_state_lengths, 0, sizeof jpegwrite_state_lengths);
    uint32_t next = 0u;
    uint32_t code = 0u;
    for (uint32_t length = 1u; length <= 16u; length++) {
        for (uint32_t taken = 0u; taken < table->counts[length - 1u]; taken++) {
            uint32_t symbol = table->symbols[next];
            jpegwrite_state_bits[symbol] = code;
            jpegwrite_state_lengths[symbol] = length;
            next++;
            code++;
        }
        code <<= 1u;
    }
}

static void jpegwrite_state_check_table(ctest_t *test, uint32_t index, bool is_dc,
                                        bool is_chroma) {
    jpegwrite_huff_table_t table = jpegwrite_dht_entry(index);
    jpegwrite_state_expect_codes(&table);
    uint32_t symbols = is_dc ? 12u : 256u;
    for (uint32_t symbol = 0u; symbol < symbols; symbol++) {
        jpegwrite_huff_code_t code = is_dc ? jpegwrite_dc_code(is_chroma, symbol)
                                           : jpegwrite_ac_code(is_chroma, symbol);
        CHECK_EQ_U64(test, code.bits, jpegwrite_state_bits[symbol]);
        CHECK_EQ_U64(test, code.length, jpegwrite_state_lengths[symbol]);
    }
}

static void jpegwrite_state_codes_follow_dht_tables(ctest_t *test) {
    jpegwrite_state_check_table(test, 0u, true, false);
    jpegwrite_state_check_table(test, 1u, false, false);
    jpegwrite_state_check_table(test, 2u, true, true);
    jpegwrite_state_check_table(test, 3u, false, true);
}

static void jpegwrite_state_null_row_and_length_refused(ctest_t *test) {
    jpegwrite_request_t req = {1u, 1u, 50u, jpegwrite_state_first,
                               sizeof jpegwrite_state_first};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_state_work, &req), 0);
    CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_state_work, NULL), 1);
    CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_state_work, jpegwrite_state_row), 1);
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_state_work, &req), 0);
    CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_state_work, jpegwrite_state_row), 0);
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_state_work, NULL), 1);
}

static size_t jpegwrite_state_encode(uint8_t *out, size_t capacity) {
    jpegwrite_request_t req = {16u, 16u, 90u, out, capacity};
    uint32_t seed = 1u;
    size_t length = 0u;
    if (jpegwrite_begin(&jpegwrite_state_work, &req) != JPEGWRITE_OK) {
        return 0u;
    }
    for (uint32_t row = 0u; row < 16u; row++) {
        for (uint32_t index = 0u; index < sizeof jpegwrite_state_row; index++) {
            seed = (seed * 1664525u) + 1013904223u;
            jpegwrite_state_row[index] = (uint8_t)(seed >> 24);
        }
        if (jpegwrite_row(&jpegwrite_state_work, jpegwrite_state_row) != JPEGWRITE_OK) {
            return 0u;
        }
    }
    if (jpegwrite_end(&jpegwrite_state_work, &length) != JPEGWRITE_OK) {
        return 0u;
    }
    return length;
}

static void jpegwrite_state_retry_after_scan_overflow(ctest_t *test) {
    size_t wanted = jpegwrite_state_encode(jpegwrite_state_first, sizeof jpegwrite_state_first);
    CHECK(test, wanted > 700u);
    for (size_t capacity = 610u; capacity < 660u; capacity++) {
        CHECK_EQ_U64(test, jpegwrite_state_encode(jpegwrite_state_again, capacity), 0u);
        size_t length = jpegwrite_state_encode(jpegwrite_state_again,
                                               sizeof jpegwrite_state_again);
        CHECK_EQ_MEM(test, jpegwrite_state_again, length, jpegwrite_state_first, wanted);
    }
}

CTEST_SUITE("jpegwrite_state",
    {"codes_follow_dht_tables", jpegwrite_state_codes_follow_dht_tables},
    {"null_row_and_length_refused", jpegwrite_state_null_row_and_length_refused},
    {"retry_after_scan_overflow", jpegwrite_state_retry_after_scan_overflow}
)
