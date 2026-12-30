#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/bytes.h"

static const unsigned char COUNTED[] = {0x00, 0xF1, 0xE2, 0xD3, 0xC4, 0xB5, 0xA6, 0x97, 0x88, 0x00};

static void the_lowest_byte_first(ctest_t *t) {
    CHECK_EQ_U64(t, core_load_le16(COUNTED + 1), 0xE2F1u);
    CHECK_EQ_U64(t, core_load_le32(COUNTED + 1), 0xC4D3E2F1u);
    CHECK_EQ_U64(t, core_load_le64(COUNTED + 1), 0x8897A6B5C4D3E2F1u);
}

static void the_highest_byte_first(ctest_t *t) {
    CHECK_EQ_U64(t, core_load_be16(COUNTED + 1), 0xF1E2u);
    CHECK_EQ_U64(t, core_load_be32(COUNTED + 1), 0xF1E2D3C4u);
    CHECK_EQ_U64(t, core_load_be64(COUNTED + 1), 0xF1E2D3C4B5A69788u);
}

static bool only_these_written(const unsigned char *written, const unsigned char *wanted, size_t count) {
    for (size_t place = count; place < sizeof COUNTED; place++) {
        if (written[place] != 0x5A) return false;
    }
    return memcmp(written, wanted, count) == 0;
}

static void a_store_writes_its_bytes_and_no_more(ctest_t *t) {
    unsigned char written[6][sizeof COUNTED];
    memset(written, 0x5A, sizeof written);
    core_store_le16(written[0], 0xE2F1u);
    core_store_le32(written[1], 0xC4D3E2F1u);
    core_store_le64(written[2], 0x8897A6B5C4D3E2F1u);
    core_store_be16(written[3], 0xF1E2u);
    core_store_be32(written[4], 0xF1E2D3C4u);
    core_store_be64(written[5], 0xF1E2D3C4B5A69788u);
    for (size_t row = 0; row < 6; row++) CHECK(t, only_these_written(written[row], COUNTED + 1, (size_t)2 << row % 3));
}

static void each_bit_comes_back_from_its_own_place(ctest_t *t) {
    unsigned char bytes[sizeof(uint64_t)];
    for (uint32_t bit = 0; bit < 64; bit++) {
        uint64_t value = UINT64_C(1) << bit;
        core_store_le64(bytes, value);
        CHECK(t, bytes[bit / 8] == 1u << bit % 8 && core_load_le64(bytes) == value);
        core_store_be64(bytes, value);
        CHECK(t, bytes[7 - bit / 8] == 1u << bit % 8 && core_load_be64(bytes) == value);
    }
}

CTEST_SUITE("bytes",
    {"the_lowest_byte_first", the_lowest_byte_first},
    {"the_highest_byte_first", the_highest_byte_first},
    {"a_store_writes_its_bytes_and_no_more", a_store_writes_its_bytes_and_no_more},
    {"each_bit_comes_back_from_its_own_place", each_bit_comes_back_from_its_own_place})
