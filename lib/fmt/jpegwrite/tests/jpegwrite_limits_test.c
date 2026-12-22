#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jpeghead/jpeghead.h"
#include "lib/fmt/jpegwrite/jpegwrite.h"
#include "lib/fmt/jpegwrite/tests/jpegwrite_decoder.h"

static jpegwrite_work_t jpegwrite_lim_work;
static jpegwrite_dec_state_t jpegwrite_lim_dec;
static uint8_t jpegwrite_lim_out[65536];
static uint8_t jpegwrite_lim_row[4096 * 3];

static void jpegwrite_lim_fill_row(uint32_t width, uint32_t row) {
    for (uint32_t col = 0u; col < width; col++) {
        jpegwrite_lim_row[col * 3u] = (uint8_t)((col + row * 7u) & 0xFFu);
        jpegwrite_lim_row[(col * 3u) + 1u] = (uint8_t)((col * 3u + row * 5u) & 0xFFu);
        jpegwrite_lim_row[(col * 3u) + 2u] = (uint8_t)((col * 11u + row) & 0xFFu);
    }
}

static size_t jpegwrite_lim_run_ok(ctest_t *test, uint32_t width, uint32_t height,
                                   uint32_t quality) {
    jpegwrite_request_t req = {width, height, quality, jpegwrite_lim_out,
                               sizeof jpegwrite_lim_out};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &req), 0);
    for (uint32_t row = 0u; row < height; row++) {
        jpegwrite_lim_fill_row(width, row);
        CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row), 0);
    }
    size_t length = 0u;
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_lim_work, &length), 0);
    jpeghead_info_t info;
    CHECK_EQ_I64(test, jpeghead_read(jpegwrite_lim_out, length, &info), 0);
    CHECK_EQ_U64(test, info.width, width);
    CHECK_EQ_U64(test, info.height, height);
    CHECK_EQ_U64(test, jpegwrite_dec_decode(&jpegwrite_lim_dec, jpegwrite_lim_out,
                                            length, NULL), 0u);
    CHECK_EQ_U64(test, jpegwrite_lim_dec.stats.width, width);
    CHECK_EQ_U64(test, jpegwrite_lim_dec.stats.height, height);
    return length;
}

static void jpegwrite_lim_sizes_accepted(ctest_t *test) {
    static const uint32_t sizes[5] = {1u, 7u, 8u, 9u, 4096u};
    for (uint32_t idx = 0u; idx < 5u; idx++) {
        (void)jpegwrite_lim_run_ok(test, sizes[idx], 1u, 75u);
        (void)jpegwrite_lim_run_ok(test, 1u, sizes[idx], 75u);
    }
    (void)jpegwrite_lim_run_ok(test, 7u, 9u, 75u);
    (void)jpegwrite_lim_run_ok(test, 9u, 7u, 75u);
}

static void jpegwrite_lim_sizes_and_quality_refused(ctest_t *test) {
    jpegwrite_request_t bad_w0 = {0u, 8u, 75u, jpegwrite_lim_out, sizeof jpegwrite_lim_out};
    jpegwrite_request_t bad_w1 = {4097u, 8u, 75u, jpegwrite_lim_out, sizeof jpegwrite_lim_out};
    jpegwrite_request_t bad_h0 = {8u, 0u, 75u, jpegwrite_lim_out, sizeof jpegwrite_lim_out};
    jpegwrite_request_t bad_h1 = {8u, 4097u, 75u, jpegwrite_lim_out, sizeof jpegwrite_lim_out};
    jpegwrite_request_t bad_q0 = {8u, 8u, 0u, jpegwrite_lim_out, sizeof jpegwrite_lim_out};
    jpegwrite_request_t bad_q1 = {8u, 8u, 101u, jpegwrite_lim_out, sizeof jpegwrite_lim_out};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &bad_w0), 2);
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &bad_w1), 2);
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &bad_h0), 3);
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &bad_h1), 3);
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &bad_q0), 4);
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &bad_q1), 4);
    (void)jpegwrite_lim_run_ok(test, 8u, 8u, 1u);
    (void)jpegwrite_lim_run_ok(test, 8u, 8u, 100u);
}

static void jpegwrite_lim_feed_short(ctest_t *test, size_t capacity) {
    jpegwrite_request_t short_req = {17u, 9u, 95u, jpegwrite_lim_out, capacity};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &short_req), 0);
    jpegwrite_rc_t row_status = JPEGWRITE_OK;
    uint32_t overflow_count = 0u;
    for (uint32_t row = 0u; row < 9u; row++) {
        jpegwrite_lim_fill_row(17u, row);
        row_status = jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row);
        if (row_status == 5) {
            overflow_count += 1u;
        }
    }
    size_t length = 999u;
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_lim_work, &length), 5);
    CHECK(test, row_status == 0 || (row_status == 5 && overflow_count >= 1u));
    CHECK_EQ_U64(test, length, 0u);
}

static void jpegwrite_lim_buffer_exact_and_minus_one(ctest_t *test) {
    size_t exact = jpegwrite_lim_run_ok(test, 17u, 9u, 95u);
    memset(jpegwrite_lim_out, 0xA5, sizeof jpegwrite_lim_out);
    jpegwrite_lim_feed_short(test, exact - 1u);
    for (size_t idx = exact - 1u; idx < exact + 64u; idx++) {
        CHECK_EQ_U64(test, jpegwrite_lim_out[idx], 0xA5u);
    }
    jpegwrite_request_t exact_req = {17u, 9u, 95u, jpegwrite_lim_out, exact};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &exact_req), 0);
    for (uint32_t row = 0u; row < 9u; row++) {
        jpegwrite_lim_fill_row(17u, row);
        CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row), 0);
    }
    size_t length = 0u;
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_lim_work, &length), 0);
    CHECK_EQ_U64(test, length, exact);
    CHECK_EQ_U64(test, jpegwrite_lim_out[exact], 0xA5u);
}

static void jpegwrite_lim_buffer_header_and_retry(ctest_t *test) {
    memset(jpegwrite_lim_out, 0x5A, 1024u);
    jpegwrite_request_t tiny_req = {16u, 16u, 100u, jpegwrite_lim_out, 606u};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &tiny_req), 5);
    CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, NULL), 5);
    size_t length = 77u;
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_lim_work, &length), 5);
    CHECK_EQ_U64(test, length, 0u);
    for (size_t idx = 606u; idx < 640u; idx++) {
        CHECK_EQ_U64(test, jpegwrite_lim_out[idx], 0x5Au);
    }
    jpegwrite_request_t retry_req = {16u, 16u, 50u, jpegwrite_lim_out, 800u};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &retry_req), 0);
    for (uint32_t row = 0u; row < 16u; row++) {
        jpegwrite_lim_fill_row(16u, row);
        CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row), 0);
    }
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_lim_work, &length), 0);
    CHECK(test, length > 609u && length <= 800u);
}

static void jpegwrite_lim_missing_and_extra_rows(ctest_t *test) {
    jpegwrite_request_t req = {8u, 9u, 75u, jpegwrite_lim_out, sizeof jpegwrite_lim_out};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &req), 0);
    for (uint32_t row = 0u; row < 8u; row++) {
        jpegwrite_lim_fill_row(8u, row);
        CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row), 0);
    }
    size_t length = 55u;
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_lim_work, &length), 7);
    CHECK_EQ_U64(test, length, 0u);
    CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row), 7);
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &req), 0);
    for (uint32_t row = 0u; row < 9u; row++) {
        jpegwrite_lim_fill_row(8u, row);
        CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row), 0);
    }
    CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row), 8);
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_lim_work, &length), 8);
    CHECK_EQ_U64(test, length, 0u);
}

static void jpegwrite_lim_first_error_and_nulls(ctest_t *test) {
    memset(&jpegwrite_lim_work, 0, sizeof jpegwrite_lim_work);
    size_t length = 123u;
    CHECK_EQ_I64(test, jpegwrite_begin(NULL, NULL), 1);
    CHECK_EQ_I64(test, jpegwrite_row(NULL, NULL), 1);
    CHECK_EQ_I64(test, jpegwrite_end(NULL, &length), 1);
    CHECK_EQ_U64(test, length, 0u);
    CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row), 6);
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_lim_work, &length), 6);
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, NULL), 1);
    CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row), 1);
    jpegwrite_request_t bad_w = {0u, 8u, 75u, jpegwrite_lim_out, sizeof jpegwrite_lim_out};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &bad_w), 2);
    CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, NULL), 2);
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_lim_work, NULL), 2);
    jpegwrite_request_t null_out = {8u, 8u, 75u, NULL, 1024u};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &null_out), 1);
    jpegwrite_request_t good = {1u, 1u, 50u, jpegwrite_lim_out, sizeof jpegwrite_lim_out};
    CHECK_EQ_I64(test, jpegwrite_begin(&jpegwrite_lim_work, &good), 0);
    CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row), 0);
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_lim_work, &length), 0);
    CHECK_EQ_I64(test, jpegwrite_row(&jpegwrite_lim_work, jpegwrite_lim_row), 9);
    CHECK_EQ_I64(test, jpegwrite_end(&jpegwrite_lim_work, &length), 9);
}

CTEST_SUITE("jpegwrite_limits",
    {"sizes_accepted", jpegwrite_lim_sizes_accepted},
    {"sizes_and_quality_refused", jpegwrite_lim_sizes_and_quality_refused},
    {"buffer_exact_and_minus_one", jpegwrite_lim_buffer_exact_and_minus_one},
    {"buffer_header_and_retry", jpegwrite_lim_buffer_header_and_retry},
    {"missing_and_extra_rows", jpegwrite_lim_missing_and_extra_rows},
    {"first_error_and_nulls", jpegwrite_lim_first_error_and_nulls}
)
