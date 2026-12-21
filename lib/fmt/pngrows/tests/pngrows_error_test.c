#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pngrows/fixture_bad_bit_depth.h"
#include "lib/fmt/pngrows/fixture_bad_chunk_length.h"
#include "lib/fmt/pngrows/fixture_bad_color_type.h"
#include "lib/fmt/pngrows/fixture_bad_compression.h"
#include "lib/fmt/pngrows/fixture_bad_crc.h"
#include "lib/fmt/pngrows/fixture_bad_filter.h"
#include "lib/fmt/pngrows/fixture_bad_filter_method.h"
#include "lib/fmt/pngrows/fixture_bad_height_large.h"
#include "lib/fmt/pngrows/fixture_bad_height_zero.h"
#include "lib/fmt/pngrows/fixture_bad_ihdr_crc.h"
#include "lib/fmt/pngrows/fixture_bad_ihdr_length.h"
#include "lib/fmt/pngrows/fixture_bad_iend_length.h"
#include "lib/fmt/pngrows/fixture_bad_inflate.h"
#include "lib/fmt/pngrows/fixture_bad_interlace.h"
#include "lib/fmt/pngrows/fixture_bad_signature.h"
#include "lib/fmt/pngrows/fixture_bad_width_large.h"
#include "lib/fmt/pngrows/fixture_bad_width_zero.h"
#include "lib/fmt/pngrows/fixture_idat_nonconsecutive.h"
#include "lib/fmt/pngrows/fixture_ihdr_not_first.h"
#include "lib/fmt/pngrows/fixture_long_data.h"
#include "lib/fmt/pngrows/fixture_missing_idat.h"
#include "lib/fmt/pngrows/fixture_missing_iend.h"
#include "lib/fmt/pngrows/fixture_plte.h"
#include "lib/fmt/pngrows/fixture_short_data.h"
#include "lib/fmt/pngrows/fixture_trailing.h"
#include "lib/fmt/pngrows/fixture_truncated.h"
#include "lib/fmt/pngrows/fixture_unknown_critical.h"
#include "lib/fmt/pngrows/pngrows.h"

enum {
    PNGROWS_ERROR_TEST_HUGE_IDAT = 1048577,
    PNGROWS_ERROR_TEST_HUGE_FILE = 1048700
};

typedef struct pngrows_error_test_state_t {
    uint32_t calls;
    uint32_t row_sum;
    size_t total_length;
    bool saw_rgb;
} pngrows_error_test_state_t;

static pngrows_work_t pngrows_error_test_work;
static uint8_t pngrows_error_test_huge_png[PNGROWS_ERROR_TEST_HUGE_FILE];
static size_t pngrows_error_test_huge_length;
static bool pngrows_error_test_huge_ready;

static bool pngrows_error_test_sink(void *context, uint32_t row, const uint8_t *rgb, size_t length) {
    pngrows_error_test_state_t *state = context;
    state->calls++;
    state->row_sum += row;
    state->total_length += length;
    state->saw_rgb = rgb != NULL;
    return true;
}

static pngrows_rc_t pngrows_error_test_run(const uint8_t *bytes, size_t length,
                                           pngrows_error_test_state_t *state, inflate_rc *code) {
    memset(state, 0, sizeof *state);
    *code = INFLATE_TRUNCATED;
    pngrows_request_t request = {pngrows_error_test_sink, state, code};
    return pngrows_read(bytes, length, &pngrows_error_test_work, &request);
}

static void pngrows_error_test_expect(ctest_t *test, const uint8_t *bytes, size_t length,
                                      pngrows_rc_t expected) {
    pngrows_error_test_state_t state;
    inflate_rc code = INFLATE_TRUNCATED;
    pngrows_rc_t status = pngrows_error_test_run(bytes, length, &state, &code);
    CHECK_EQ_I64(test, status, expected);
}

static uint32_t pngrows_error_test_crc32(const uint8_t *bytes, size_t length) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t index = 0; index < length; index++) {
        uint32_t next = bytes[index];
        crc ^= next;
        for (uint32_t bit = 0; bit < 8u; bit++) {
            uint32_t mask = 0u - (crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static void pngrows_error_test_store_be32(uint8_t *target, uint32_t value) {
    target[0] = (value >> 24) & 0xFFu;
    target[1] = (value >> 16) & 0xFFu;
    target[2] = (value >> 8) & 0xFFu;
    target[3] = value & 0xFFu;
}

static size_t pngrows_error_test_write_chunk(uint8_t *target, const char *type,
                                             const uint8_t *data, uint32_t length) {
    pngrows_error_test_store_be32(target, length);
    memcpy(target + 4, type, 4);
    if (data != NULL && length > 0u) {
        memcpy(target + 8, data, length);
    }
    uint32_t crc = pngrows_error_test_crc32(target + 4, 4u + length);
    pngrows_error_test_store_be32(target + 8u + length, crc);
    return 12u + length;
}

static void pngrows_error_test_build_huge(void) {
    static const uint8_t signature[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    static const uint8_t ihdr[13] = {0, 0, 0, 1, 0, 0, 0, 1, 8, 2, 0, 0, 0};
    memcpy(pngrows_error_test_huge_png, signature, 8);
    size_t position = 8;
    position += pngrows_error_test_write_chunk(pngrows_error_test_huge_png + position, "IHDR", ihdr, 13);
    position += pngrows_error_test_write_chunk(pngrows_error_test_huge_png + position, "IDAT", NULL,
                                               PNGROWS_ERROR_TEST_HUGE_IDAT);
    position += pngrows_error_test_write_chunk(pngrows_error_test_huge_png + position, "IEND", NULL, 0);
    pngrows_error_test_huge_length = position;
}

static void pngrows_error_test_refuses_bad_crc(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_bad_crc, pngrows_fixture_bad_crc_len,
                              PNGROWS_BAD_CRC);
}

static void pngrows_error_test_refuses_bad_ihdr_crc(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_bad_ihdr_crc, pngrows_fixture_bad_ihdr_crc_len,
                              PNGROWS_BAD_CRC);
}

static void pngrows_error_test_refuses_truncated_file(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_truncated, pngrows_fixture_truncated_len,
                              PNGROWS_TRUNCATED);
}

static void pngrows_error_test_refuses_trailing_bytes(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_trailing, pngrows_fixture_trailing_len,
                              PNGROWS_TRAILING_DATA);
}

static void pngrows_error_test_refuses_plte(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_plte, pngrows_fixture_plte_len,
                              PNGROWS_PLTE_REFUSED);
}

static void pngrows_error_test_refuses_unknown_critical_chunk(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_unknown_critical,
                              pngrows_fixture_unknown_critical_len, PNGROWS_UNKNOWN_CRITICAL);
}

static void pngrows_error_test_refuses_nonconsecutive_idat(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_idat_nonconsecutive,
                              pngrows_fixture_idat_nonconsecutive_len,
                              PNGROWS_IDAT_NOT_CONSECUTIVE);
}

static void pngrows_error_test_refuses_idat_too_large(ctest_t *test) {
    if (!pngrows_error_test_huge_ready) {
        pngrows_error_test_build_huge();
        pngrows_error_test_huge_ready = true;
    }
    pngrows_error_test_expect(test, pngrows_error_test_huge_png,
                              pngrows_error_test_huge_length, PNGROWS_IDAT_TOO_LARGE);
}

static void pngrows_error_test_refuses_missing_idat(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_missing_idat,
                              pngrows_fixture_missing_idat_len, PNGROWS_MISSING_IDAT);
}

static void pngrows_error_test_refuses_missing_iend(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_missing_iend,
                              pngrows_fixture_missing_iend_len, PNGROWS_MISSING_IEND);
}

static void pngrows_error_test_refuses_bad_iend_length(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_bad_iend_length,
                              pngrows_fixture_bad_iend_length_len, PNGROWS_BAD_IEND_LENGTH);
}

static void pngrows_error_test_refuses_bad_filter_type(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_bad_filter,
                              pngrows_fixture_bad_filter_len, PNGROWS_BAD_FILTER);
}

static void pngrows_error_test_refuses_short_decompressed_size(ctest_t *test) {
    pngrows_error_test_state_t state;
    inflate_rc code = INFLATE_TRUNCATED;
    pngrows_rc_t status = pngrows_error_test_run(pngrows_fixture_short_data,
                                                 pngrows_fixture_short_data_len, &state, &code);
    CHECK_EQ_I64(test, status, PNGROWS_BAD_SIZE);
    CHECK_EQ_I64(test, code, INFLATE_OK);
    CHECK_EQ_U64(test, state.calls, 0);
}

static void pngrows_error_test_refuses_long_decompressed_size(ctest_t *test) {
    pngrows_error_test_state_t state;
    inflate_rc code = INFLATE_TRUNCATED;
    pngrows_rc_t status = pngrows_error_test_run(pngrows_fixture_long_data,
                                                 pngrows_fixture_long_data_len, &state, &code);
    CHECK_EQ_I64(test, status, PNGROWS_BAD_SIZE);
    CHECK_EQ_I64(test, code, INFLATE_TOO_LONG);
    CHECK_EQ_U64(test, state.calls, 0);
}

static void pngrows_error_test_reports_inflate_failure_code(ctest_t *test) {
    pngrows_error_test_state_t state;
    inflate_rc code = INFLATE_TRUNCATED;
    pngrows_rc_t status = pngrows_error_test_run(pngrows_fixture_bad_inflate,
                                                 pngrows_fixture_bad_inflate_len, &state, &code);
    CHECK_EQ_I64(test, status, PNGROWS_INFLATE_FAILED);
    CHECK_EQ_I64(test, code, INFLATE_BAD_HEADER);
    CHECK_EQ_I64(test, INFLATE_BAD_HEADER, 2);
    CHECK_EQ_U64(test, state.calls, 0);
}

static void pngrows_error_test_refuses_bad_signature(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_bad_signature,
                              pngrows_fixture_bad_signature_len, PNGROWS_BAD_SIGNATURE);
}

static void pngrows_error_test_refuses_ihdr_not_first(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_ihdr_not_first,
                              pngrows_fixture_ihdr_not_first_len, PNGROWS_IHDR_NOT_FIRST);
}

static void pngrows_error_test_refuses_bad_chunk_length(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_bad_chunk_length,
                              pngrows_fixture_bad_chunk_length_len, PNGROWS_BAD_CHUNK_LENGTH);
}

static void pngrows_error_test_refuses_each_bad_header_field(ctest_t *test) {
    pngrows_error_test_expect(test, pngrows_fixture_bad_width_zero,
                              pngrows_fixture_bad_width_zero_len, PNGROWS_BAD_WIDTH);
    pngrows_error_test_expect(test, pngrows_fixture_bad_width_large,
                              pngrows_fixture_bad_width_large_len, PNGROWS_BAD_WIDTH);
    pngrows_error_test_expect(test, pngrows_fixture_bad_height_zero,
                              pngrows_fixture_bad_height_zero_len, PNGROWS_BAD_HEIGHT);
    pngrows_error_test_expect(test, pngrows_fixture_bad_height_large,
                              pngrows_fixture_bad_height_large_len, PNGROWS_BAD_HEIGHT);
    pngrows_error_test_expect(test, pngrows_fixture_bad_bit_depth,
                              pngrows_fixture_bad_bit_depth_len, PNGROWS_BAD_BIT_DEPTH);
    pngrows_error_test_expect(test, pngrows_fixture_bad_color_type,
                              pngrows_fixture_bad_color_type_len, PNGROWS_BAD_COLOR_TYPE);
    pngrows_error_test_expect(test, pngrows_fixture_bad_compression,
                              pngrows_fixture_bad_compression_len, PNGROWS_BAD_COMPRESSION);
    pngrows_error_test_expect(test, pngrows_fixture_bad_filter_method,
                              pngrows_fixture_bad_filter_method_len, PNGROWS_BAD_FILTER_METHOD);
    pngrows_error_test_expect(test, pngrows_fixture_bad_interlace,
                              pngrows_fixture_bad_interlace_len, PNGROWS_BAD_INTERLACE);
    pngrows_error_test_expect(test, pngrows_fixture_bad_ihdr_length,
                              pngrows_fixture_bad_ihdr_length_len, PNGROWS_BAD_IHDR_LENGTH);
}

CTEST_SUITE("pngrows_error",
    {"pngrows_error_test_refuses_bad_crc", pngrows_error_test_refuses_bad_crc},
    {"pngrows_error_test_refuses_bad_ihdr_crc", pngrows_error_test_refuses_bad_ihdr_crc},
    {"pngrows_error_test_refuses_truncated_file", pngrows_error_test_refuses_truncated_file},
    {"pngrows_error_test_refuses_trailing_bytes", pngrows_error_test_refuses_trailing_bytes},
    {"pngrows_error_test_refuses_plte", pngrows_error_test_refuses_plte},
    {"pngrows_error_test_refuses_unknown_critical_chunk", pngrows_error_test_refuses_unknown_critical_chunk},
    {"pngrows_error_test_refuses_nonconsecutive_idat", pngrows_error_test_refuses_nonconsecutive_idat},
    {"pngrows_error_test_refuses_idat_too_large", pngrows_error_test_refuses_idat_too_large},
    {"pngrows_error_test_refuses_missing_idat", pngrows_error_test_refuses_missing_idat},
    {"pngrows_error_test_refuses_missing_iend", pngrows_error_test_refuses_missing_iend},
    {"pngrows_error_test_refuses_bad_iend_length", pngrows_error_test_refuses_bad_iend_length},
    {"pngrows_error_test_refuses_bad_filter_type", pngrows_error_test_refuses_bad_filter_type},
    {"pngrows_error_test_refuses_short_decompressed_size", pngrows_error_test_refuses_short_decompressed_size},
    {"pngrows_error_test_refuses_long_decompressed_size", pngrows_error_test_refuses_long_decompressed_size},
    {"pngrows_error_test_reports_inflate_failure_code", pngrows_error_test_reports_inflate_failure_code},
    {"pngrows_error_test_refuses_bad_signature", pngrows_error_test_refuses_bad_signature},
    {"pngrows_error_test_refuses_ihdr_not_first", pngrows_error_test_refuses_ihdr_not_first},
    {"pngrows_error_test_refuses_bad_chunk_length", pngrows_error_test_refuses_bad_chunk_length},
    {"pngrows_error_test_refuses_each_bad_header_field", pngrows_error_test_refuses_each_bad_header_field})
