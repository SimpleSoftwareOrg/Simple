#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/src/rawfile_internal.h"

enum { SLICES = 16, LONGEST = 70000, BUFFER_BYTES = LONGEST + SLICES, RANDOM_LENGTHS = 300, EVERY_LENGTH_TO = 1024 };

static unsigned char g_buffer[BUFFER_BYTES];
static uint32_t g_expected[SLICES][256];

static uint32_t reference_crc(const unsigned char *data, size_t count) {
    uint32_t crc = 0xFFFFFFFFu;
    size_t index;
    unsigned bit;
    for (index = 0; index < count; index++) {
        crc ^= data[index];
        for (bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0x82F63B78u & (0u - (crc & 1u)));
    }
    return crc ^ 0xFFFFFFFFu;
}

static uint32_t reference_entry(uint32_t value) {
    unsigned bit;
    for (bit = 0; bit < 8; bit++) value = (value >> 1) ^ (0x82F63B78u & (0u - (value & 1u)));
    return value;
}

static void fill(unsigned char *bytes, size_t count, uint32_t seed) {
    size_t index;
    for (index = 0; index < count; index++) {
        seed = seed * 1664525u + 1013904223u;
        bytes[index] = (unsigned char)(seed >> 24);
    }
}

static void build_expected(void) {
    unsigned slice;
    unsigned entry;
    for (entry = 0; entry < 256; entry++) g_expected[0][entry] = reference_entry(entry);
    for (slice = 1; slice < SLICES; slice++) {
        for (entry = 0; entry < 256; entry++) {
            uint32_t before = g_expected[slice - 1][entry];
            g_expected[slice][entry] = (before >> 8) ^ g_expected[0][before & 0xFFu];
        }
    }
}

static uint32_t load_le(const unsigned char *bytes) {
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static uint32_t eight_fold(uint32_t word, unsigned top_slice) {
    uint32_t folded = 0;
    unsigned lane;
    for (lane = 0; lane < 4; lane++) folded ^= g_expected[top_slice - lane][(word >> (8 * lane)) & 0xFFu];
    return folded;
}

static uint32_t slicing_by_8(const unsigned char *data, size_t count) {
    uint32_t crc = 0xFFFFFFFFu;
    size_t index = 0;
    while (count - index >= 8) {
        crc = eight_fold(load_le(data + index) ^ crc, 7) ^ eight_fold(load_le(data + index + 4), 3);
        index += 8;
    }
    for (; index < count; index++) crc = g_expected[0][(crc ^ data[index]) & 0xFFu] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

static void t_tables_regenerate_from_the_polynomial(ctest_t *test) {
    unsigned slice;
    unsigned entry;
    build_expected();
    for (slice = 0; slice < SLICES; slice++) {
        for (entry = 0; entry < 256; entry++) {
            CHECK_EQ_U64(test, rawfile_crc_tables[slice][entry], g_expected[slice][entry]);
        }
    }
}

static void t_table_shape_is_sixteen_slices_of_256_entries(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof rawfile_crc_tables, 16u * 256u * 4u);
    CHECK_EQ_U64(test, sizeof rawfile_crc_tables[0], 256u * 4u);
}

static void t_every_length_to_64_at_every_offset_equals_the_bitwise_reference(ctest_t *test) {
    unsigned offset;
    size_t count;
    fill(g_buffer, sizeof g_buffer, 12345u);
    for (offset = 0; offset < SLICES; offset++) {
        for (count = 0; count <= 64; count++) {
            CHECK_EQ_U64(test, rawfile_crc32c(g_buffer + offset, count), reference_crc(g_buffer + offset, count));
        }
    }
}

static void check_pattern(ctest_t *test, unsigned char value, size_t count) {
    unsigned offset;
    memset(g_buffer, value, sizeof g_buffer);
    for (offset = 0; offset < SLICES; offset++) {
        CHECK_EQ_U64(test, rawfile_crc32c(g_buffer + offset, count), reference_crc(g_buffer + offset, count));
    }
}

static void t_constant_bytes_equal_the_bitwise_reference(ctest_t *test) {
    check_pattern(test, 0x00u, 200);
    check_pattern(test, 0xFFu, 200);
    check_pattern(test, 0x80u, 201);
    check_pattern(test, 0x01u, 199);
}

static void t_long_records_equal_the_bitwise_reference(ctest_t *test) {
    static const size_t counts[] = {65,  71,  72,  73,  79,   80,   81,   127,  128,   129,   143,
                                    144, 145, 255, 256, 257, 1000, 1024, 4093, 65536, 69999, 70000};
    size_t which;
    fill(g_buffer, sizeof g_buffer, 777u);
    for (which = 0; which < sizeof counts / sizeof counts[0]; which++) {
        CHECK_EQ_U64(test, rawfile_crc32c(g_buffer + 3, counts[which]), reference_crc(g_buffer + 3, counts[which]));
    }
}

static void t_every_byte_value_at_every_position_of_a_word_matters(ctest_t *test) {
    unsigned char bytes[32];
    unsigned position;
    unsigned value;
    for (position = 0; position < sizeof bytes; position++) {
        for (value = 0; value < 256; value++) {
            memset(bytes, 0, sizeof bytes);
            bytes[position] = (unsigned char)value;
            CHECK_EQ_U64(test, rawfile_crc32c(bytes, sizeof bytes), reference_crc(bytes, sizeof bytes));
        }
    }
}

static void check_every_offset(ctest_t *test, size_t count) {
    unsigned offset;
    for (offset = 0; offset < SLICES; offset++) {
        CHECK_EQ_U64(test, rawfile_crc32c(g_buffer + offset, count), slicing_by_8(g_buffer + offset, count));
    }
}

static void t_slicing_by_8_kept_in_the_test_equals_the_bitwise_reference(ctest_t *test) {
    static const size_t counts[] = {0, 1, 7, 8, 9, 15, 16, 17, 1000, 4093};
    size_t which;
    build_expected();
    fill(g_buffer, sizeof g_buffer, 4242u);
    for (which = 0; which < sizeof counts / sizeof counts[0]; which++) {
        CHECK_EQ_U64(test, slicing_by_8(g_buffer + 5, counts[which]), reference_crc(g_buffer + 5, counts[which]));
    }
}

static void t_every_length_to_1024_at_every_offset_equals_slicing_by_8(ctest_t *test) {
    uint32_t seed = 1u;
    size_t count;
    build_expected();
    for (count = 0; count <= EVERY_LENGTH_TO; count++) {
        seed = seed * 7919u + 1u;
        fill(g_buffer, count + SLICES, seed);
        check_every_offset(test, count);
    }
}

static void t_random_lengths_to_70000_at_every_offset_equal_slicing_by_8(ctest_t *test) {
    uint32_t seed = 2026u;
    unsigned round;
    build_expected();
    for (round = 0; round < RANDOM_LENGTHS; round++) {
        size_t count;
        seed = seed * 1664525u + 1013904223u;
        count = (size_t)(seed % (LONGEST + 1u));
        fill(g_buffer, count + SLICES, seed);
        check_every_offset(test, count);
    }
    fill(g_buffer, sizeof g_buffer, 99u);
    check_every_offset(test, LONGEST);
}

CTEST_SUITE("rawfile_crc_slicing",
            {"tables_regenerate_from_the_polynomial", t_tables_regenerate_from_the_polynomial},
            {"table_shape_is_sixteen_slices_of_256_entries", t_table_shape_is_sixteen_slices_of_256_entries},
            {"every_length_to_64_at_every_offset_equals_the_bitwise_reference", t_every_length_to_64_at_every_offset_equals_the_bitwise_reference},
            {"constant_bytes_equal_the_bitwise_reference", t_constant_bytes_equal_the_bitwise_reference},
            {"long_records_equal_the_bitwise_reference", t_long_records_equal_the_bitwise_reference},
            {"every_byte_value_at_every_position_of_a_word_matters", t_every_byte_value_at_every_position_of_a_word_matters},
            {"slicing_by_8_kept_in_the_test_equals_the_bitwise_reference",
             t_slicing_by_8_kept_in_the_test_equals_the_bitwise_reference},
            {"every_length_to_1024_at_every_offset_equals_slicing_by_8", t_every_length_to_1024_at_every_offset_equals_slicing_by_8},
            {"random_lengths_to_70000_at_every_offset_equal_slicing_by_8",
             t_random_lengths_to_70000_at_every_offset_equal_slicing_by_8})
