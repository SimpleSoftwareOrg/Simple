#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/pngrows/fixture_bad_bit_depth.h"
#include "lib/fmt/pngrows/fixture_bad_chunk_length.h"
#include "lib/fmt/pngrows/fixture_bad_color_type.h"
#include "lib/fmt/pngrows/fixture_bad_compression.h"
#include "lib/fmt/pngrows/fixture_bad_filter_method.h"
#include "lib/fmt/pngrows/fixture_bad_height_large.h"
#include "lib/fmt/pngrows/fixture_bad_height_zero.h"
#include "lib/fmt/pngrows/fixture_bad_ihdr_crc.h"
#include "lib/fmt/pngrows/fixture_bad_ihdr_length.h"
#include "lib/fmt/pngrows/fixture_bad_interlace.h"
#include "lib/fmt/pngrows/fixture_bad_signature.h"
#include "lib/fmt/pngrows/fixture_bad_width_large.h"
#include "lib/fmt/pngrows/fixture_bad_width_zero.h"
#include "lib/fmt/pngrows/fixture_frame_1280x800.h"
#include "lib/fmt/pngrows/fixture_ihdr_not_first.h"
#include "lib/fmt/pngrows/fixture_rgb_1x1.h"
#include "lib/fmt/pngrows/fixture_rgba_1x1.h"
#include "lib/fmt/pngrows/pngrows.h"

static void pngrows_info_test_expect_code(ctest_t *test, const uint8_t *bytes, size_t length,
                                          pngrows_rc_t expected) {
    pngrows_info_t info;
    pngrows_rc_t status = pngrows_info(bytes, length, &info);
    CHECK_EQ_I64(test, status, expected);
}

static void pngrows_info_test_result_codes_are_pinned(ctest_t *test) {
    CHECK_EQ_I64(test, PNGROWS_OK, 0);
    CHECK_EQ_I64(test, PNGROWS_BAD_SIGNATURE, 1);
    CHECK_EQ_I64(test, PNGROWS_TRUNCATED, 2);
    CHECK_EQ_I64(test, PNGROWS_BAD_CHUNK_LENGTH, 3);
    CHECK_EQ_I64(test, PNGROWS_BAD_CRC, 4);
    CHECK_EQ_I64(test, PNGROWS_IHDR_NOT_FIRST, 5);
    CHECK_EQ_I64(test, PNGROWS_BAD_IHDR_LENGTH, 6);
    CHECK_EQ_I64(test, PNGROWS_BAD_WIDTH, 7);
    CHECK_EQ_I64(test, PNGROWS_BAD_HEIGHT, 8);
    CHECK_EQ_I64(test, PNGROWS_BAD_BIT_DEPTH, 9);
    CHECK_EQ_I64(test, PNGROWS_BAD_COLOR_TYPE, 10);
    CHECK_EQ_I64(test, PNGROWS_BAD_COMPRESSION, 11);
    CHECK_EQ_I64(test, PNGROWS_BAD_FILTER_METHOD, 12);
    CHECK_EQ_I64(test, PNGROWS_BAD_INTERLACE, 13);
    CHECK_EQ_I64(test, PNGROWS_UNKNOWN_CRITICAL, 14);
    CHECK_EQ_I64(test, PNGROWS_PLTE_REFUSED, 15);
    CHECK_EQ_I64(test, PNGROWS_IDAT_NOT_CONSECUTIVE, 16);
    CHECK_EQ_I64(test, PNGROWS_IDAT_TOO_LARGE, 17);
    CHECK_EQ_I64(test, PNGROWS_MISSING_IDAT, 18);
    CHECK_EQ_I64(test, PNGROWS_MISSING_IEND, 19);
    CHECK_EQ_I64(test, PNGROWS_BAD_IEND_LENGTH, 20);
    CHECK_EQ_I64(test, PNGROWS_TRAILING_DATA, 21);
    CHECK_EQ_I64(test, PNGROWS_BAD_SIZE, 22);
    CHECK_EQ_I64(test, PNGROWS_BAD_FILTER, 23);
    CHECK_EQ_I64(test, PNGROWS_INFLATE_FAILED, 24);
    CHECK_EQ_I64(test, PNGROWS_SINK_REFUSED, 25);
    CHECK_EQ_I64(test, PNGROWS_ARG, 26);
}

static void pngrows_info_test_reads_rgb_image_size(ctest_t *test) {
    pngrows_info_t info;
    pngrows_rc_t status = pngrows_info(pngrows_fixture_rgb_1x1, pngrows_fixture_rgb_1x1_len, &info);
    CHECK_EQ_I64(test, status, PNGROWS_OK);
    CHECK_EQ_U64(test, info.width, 1);
    CHECK_EQ_U64(test, info.height, 1);
}

static void pngrows_info_test_reads_rgba_image_size(ctest_t *test) {
    pngrows_info_t info;
    pngrows_rc_t status = pngrows_info(pngrows_fixture_rgba_1x1, pngrows_fixture_rgba_1x1_len, &info);
    CHECK_EQ_I64(test, status, PNGROWS_OK);
    CHECK_EQ_U64(test, info.width, 1);
    CHECK_EQ_U64(test, info.height, 1);
}

static void pngrows_info_test_reads_only_signature_and_ihdr(ctest_t *test) {
    pngrows_info_t info;
    pngrows_rc_t status = pngrows_info(pngrows_fixture_rgb_1x1, 33, &info);
    CHECK_EQ_I64(test, status, PNGROWS_OK);
    CHECK_EQ_U64(test, info.width, 1);
    CHECK_EQ_U64(test, info.height, 1);
}

static void pngrows_info_test_reads_frame_size(ctest_t *test) {
    pngrows_info_t info;
    pngrows_rc_t status = pngrows_info(pngrows_fixture_frame_1280x800,
                                       pngrows_fixture_frame_1280x800_len, &info);
    CHECK_EQ_I64(test, status, PNGROWS_OK);
    CHECK_EQ_U64(test, info.width, 1280);
    CHECK_EQ_U64(test, info.height, 800);
}

static void pngrows_info_test_limits_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, PNGROWS_WIDTH_MAX, 4096);
    CHECK_EQ_U64(test, PNGROWS_HEIGHT_MAX, 4096);
    CHECK_EQ_U64(test, PNGROWS_IDAT_MAX, 1048576);
    CHECK_EQ_U64(test, PNGROWS_ROW_MAX, 16385);
    CHECK_EQ_U64(test, sizeof(pngrows_work_t), 1115368);
}

static void pngrows_info_test_refuses_bad_signature(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_signature,
                                  pngrows_fixture_bad_signature_len, PNGROWS_BAD_SIGNATURE);
}

static void pngrows_info_test_refuses_truncated_signature(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_rgb_1x1, 7, PNGROWS_TRUNCATED);
    pngrows_info_test_expect_code(test, pngrows_fixture_rgb_1x1, 20, PNGROWS_TRUNCATED);
}

static void pngrows_info_test_refuses_bad_width_zero(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_width_zero,
                                  pngrows_fixture_bad_width_zero_len, PNGROWS_BAD_WIDTH);
}

static void pngrows_info_test_refuses_bad_width_large(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_width_large,
                                  pngrows_fixture_bad_width_large_len, PNGROWS_BAD_WIDTH);
}

static void pngrows_info_test_refuses_bad_height_zero(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_height_zero,
                                  pngrows_fixture_bad_height_zero_len, PNGROWS_BAD_HEIGHT);
}

static void pngrows_info_test_refuses_bad_height_large(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_height_large,
                                  pngrows_fixture_bad_height_large_len, PNGROWS_BAD_HEIGHT);
}

static void pngrows_info_test_refuses_bad_bit_depth(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_bit_depth,
                                  pngrows_fixture_bad_bit_depth_len, PNGROWS_BAD_BIT_DEPTH);
}

static void pngrows_info_test_refuses_bad_color_type(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_color_type,
                                  pngrows_fixture_bad_color_type_len, PNGROWS_BAD_COLOR_TYPE);
}

static void pngrows_info_test_refuses_bad_compression(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_compression,
                                  pngrows_fixture_bad_compression_len, PNGROWS_BAD_COMPRESSION);
}

static void pngrows_info_test_refuses_bad_filter_method(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_filter_method,
                                  pngrows_fixture_bad_filter_method_len, PNGROWS_BAD_FILTER_METHOD);
}

static void pngrows_info_test_refuses_bad_interlace(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_interlace,
                                  pngrows_fixture_bad_interlace_len, PNGROWS_BAD_INTERLACE);
}

static void pngrows_info_test_refuses_bad_ihdr_length(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_ihdr_length,
                                  pngrows_fixture_bad_ihdr_length_len, PNGROWS_BAD_IHDR_LENGTH);
}

static void pngrows_info_test_refuses_ihdr_not_first(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_ihdr_not_first,
                                  pngrows_fixture_ihdr_not_first_len, PNGROWS_IHDR_NOT_FIRST);
}

static void pngrows_info_test_refuses_bad_chunk_length(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_chunk_length,
                                  pngrows_fixture_bad_chunk_length_len, PNGROWS_BAD_CHUNK_LENGTH);
}

static void pngrows_info_test_refuses_bad_ihdr_crc(ctest_t *test) {
    pngrows_info_test_expect_code(test, pngrows_fixture_bad_ihdr_crc,
                                  pngrows_fixture_bad_ihdr_crc_len, PNGROWS_BAD_CRC);
}

static void pngrows_info_test_refuses_argument(ctest_t *test) {
    pngrows_info_t info;
    CHECK_EQ_I64(test, pngrows_info(NULL, 0, &info), PNGROWS_ARG);
    CHECK_EQ_I64(test, pngrows_info(pngrows_fixture_rgb_1x1, pngrows_fixture_rgb_1x1_len, NULL),
                 PNGROWS_ARG);
}

CTEST_SUITE("pngrows_info",
    {"pngrows_info_test_result_codes_are_pinned", pngrows_info_test_result_codes_are_pinned},
    {"pngrows_info_test_reads_rgb_image_size", pngrows_info_test_reads_rgb_image_size},
    {"pngrows_info_test_reads_rgba_image_size", pngrows_info_test_reads_rgba_image_size},
    {"pngrows_info_test_reads_only_signature_and_ihdr", pngrows_info_test_reads_only_signature_and_ihdr},
    {"pngrows_info_test_reads_frame_size", pngrows_info_test_reads_frame_size},
    {"pngrows_info_test_limits_are_pinned", pngrows_info_test_limits_are_pinned},
    {"pngrows_info_test_refuses_bad_signature", pngrows_info_test_refuses_bad_signature},
    {"pngrows_info_test_refuses_truncated_signature", pngrows_info_test_refuses_truncated_signature},
    {"pngrows_info_test_refuses_bad_width_zero", pngrows_info_test_refuses_bad_width_zero},
    {"pngrows_info_test_refuses_bad_width_large", pngrows_info_test_refuses_bad_width_large},
    {"pngrows_info_test_refuses_bad_height_zero", pngrows_info_test_refuses_bad_height_zero},
    {"pngrows_info_test_refuses_bad_height_large", pngrows_info_test_refuses_bad_height_large},
    {"pngrows_info_test_refuses_bad_bit_depth", pngrows_info_test_refuses_bad_bit_depth},
    {"pngrows_info_test_refuses_bad_color_type", pngrows_info_test_refuses_bad_color_type},
    {"pngrows_info_test_refuses_bad_compression", pngrows_info_test_refuses_bad_compression},
    {"pngrows_info_test_refuses_bad_filter_method", pngrows_info_test_refuses_bad_filter_method},
    {"pngrows_info_test_refuses_bad_interlace", pngrows_info_test_refuses_bad_interlace},
    {"pngrows_info_test_refuses_bad_ihdr_length", pngrows_info_test_refuses_bad_ihdr_length},
    {"pngrows_info_test_refuses_ihdr_not_first", pngrows_info_test_refuses_ihdr_not_first},
    {"pngrows_info_test_refuses_bad_chunk_length", pngrows_info_test_refuses_bad_chunk_length},
    {"pngrows_info_test_refuses_bad_ihdr_crc", pngrows_info_test_refuses_bad_ihdr_crc},
    {"pngrows_info_test_refuses_argument", pngrows_info_test_refuses_argument})
