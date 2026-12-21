#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pixcheck/pixcheck.h"

static pixcheck_request pixcheck_refusal_test_hash_request(void) {
    pixcheck_request request = {.frame_width = 4, .frame_height = 3, .rect = {0, 0, 2, 2},
                                .kind = PIXCHECK_KIND_HASH};
    return request;
}

static pixcheck_request pixcheck_refusal_test_crop_request(const uint8_t *reference, size_t length) {
    pixcheck_request request = {.frame_width = 4, .frame_height = 3, .rect = {0, 0, 2, 2},
                                .kind = PIXCHECK_KIND_CROP, .reference = reference, .reference_len = length,
                                .delta = 10, .tol_pct = 0};
    return request;
}

static void pixcheck_refusal_test_sentinel_result(pixcheck_result *result) {
    memset(result->digest, 0xA5, sizeof result->digest);
    result->differing = 0x1122334455667788ull;
    result->match = true;
}

static void pixcheck_refusal_test_check_sentinel(ctest_t *test, const pixcheck_result *result) {
    uint8_t expected[PIXCHECK_DIGEST_BYTES];
    memset(expected, 0xA5, sizeof expected);
    CHECK_EQ_MEM(test, result->digest, sizeof result->digest, expected, sizeof expected);
    CHECK_EQ_U64(test, result->differing, 0x1122334455667788ull);
    CHECK(test, result->match);
}

static void pixcheck_test_limits_pinned(ctest_t *test) {
    CHECK_EQ_I64(test, PIXCHECK_FRAME_MAX, 4096);
    CHECK_EQ_I64(test, PIXCHECK_DIGEST_BYTES, 32);
    CHECK_EQ_I64(test, PIXCHECK_RGB_CHANNELS, 3);
    CHECK_EQ_I64(test, PIXCHECK_DELTA_MAX, 255);
    CHECK_EQ_I64(test, PIXCHECK_TOL_MAX, 100);
    CHECK_EQ_I64(test, PIXCHECK_HASH_STATE_BYTES, 128);
    CHECK_EQ_U64(test, sizeof(pixcheck_run), 224);
    CHECK_EQ_U64(test, sizeof(pixcheck_result), 48);
    CHECK_EQ_U64(test, sizeof(pixcheck_request), 56);
    CHECK_EQ_U64(test, sizeof(pixcheck_row), 16);
}

static void pixcheck_test_codes_pinned(ctest_t *test) {
    CHECK_EQ_I64(test, PIXCHECK_OK, 0);
    CHECK_EQ_I64(test, PIXCHECK_REFUSED_NULL, 1);
    CHECK_EQ_I64(test, PIXCHECK_REFUSED_FRAME, 2);
    CHECK_EQ_I64(test, PIXCHECK_REFUSED_RECT, 3);
    CHECK_EQ_I64(test, PIXCHECK_REFUSED_REFERENCE, 4);
    CHECK_EQ_I64(test, PIXCHECK_REFUSED_TOLERANCE, 5);
    CHECK_EQ_I64(test, PIXCHECK_REFUSED_ROW_ORDER, 6);
    CHECK_EQ_I64(test, PIXCHECK_REFUSED_ROW_EARLY, 7);
    CHECK_EQ_I64(test, PIXCHECK_REFUSED_KIND, 8);
    CHECK_EQ_I64(test, PIXCHECK_REFUSED_HASH, 9);
    CHECK_EQ_I64(test, PIXCHECK_KIND_HASH, 0);
    CHECK_EQ_I64(test, PIXCHECK_KIND_CROP, 1);
    CHECK_EQ_I64(test, PIXCHECK_KIND_COUNT, 2);
}

static void pixcheck_test_null_arguments_refused(ctest_t *test) {
    uint8_t reference[12] = {0};
    uint8_t row_bytes[12] = {0};
    pixcheck_request request = pixcheck_refusal_test_hash_request();
    pixcheck_row row = {0, row_bytes};
    pixcheck_run run;
    pixcheck_result result;
    CHECK_EQ_I64(test, pixcheck_begin(NULL, &request), 1);
    CHECK_EQ_I64(test, pixcheck_begin(&run, NULL), 1);
    CHECK_EQ_I64(test, pixcheck_end(&run, &result), 1);
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    CHECK_EQ_I64(test, pixcheck_feed(NULL, &row), 1);
    CHECK_EQ_I64(test, pixcheck_feed(&run, NULL), 1);
    CHECK_EQ_I64(test, pixcheck_end(&run, &result), 1);
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    CHECK_EQ_I64(test, pixcheck_end(&run, NULL), 1);
    CHECK_EQ_I64(test, pixcheck_end(NULL, &result), 1);
    pixcheck_request crop = pixcheck_refusal_test_crop_request(reference, 12);
    crop.reference = NULL;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &crop), 1);
    row.bytes = NULL;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 1);
}

static void pixcheck_test_frame_over_4096_refused(ctest_t *test) {
    pixcheck_request request = pixcheck_refusal_test_hash_request();
    pixcheck_run run;
    request.frame_width = 4097;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 2);
    request.frame_width = 4096;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    request.frame_width = 4;
    request.frame_height = 4097;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 2);
    request.frame_height = 4096;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    request.frame_width = UINT32_MAX;
    request.frame_height = UINT32_MAX;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 2);
}

static void pixcheck_test_rectangle_empty_or_outside_refused(ctest_t *test) {
    pixcheck_request request = pixcheck_refusal_test_hash_request();
    pixcheck_run run;
    request.rect.width = 0;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 3);
    request = pixcheck_refusal_test_hash_request();
    request.rect.height = 0;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 3);
    request = pixcheck_refusal_test_hash_request();
    request.rect.left = 4;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 3);
    request = pixcheck_refusal_test_hash_request();
    request.rect.top = 3;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 3);
    request = pixcheck_refusal_test_hash_request();
    request.rect.left = 3;
    request.rect.width = 2;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 3);
    request = pixcheck_refusal_test_hash_request();
    request.rect.top = 2;
    request.rect.height = 2;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 3);
}

static void pixcheck_test_rectangle_overflow_zero_frame_and_fit(ctest_t *test) {
    pixcheck_request request = pixcheck_refusal_test_hash_request();
    pixcheck_run run;
    request.rect.left = UINT32_MAX;
    request.rect.width = UINT32_MAX;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 3);
    request = pixcheck_refusal_test_hash_request();
    request.rect = (pixcheck_rect){2, 1, 2, 2};
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    request.frame_width = 0;
    request.rect = (pixcheck_rect){0, 0, 1, 1};
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 3);
}

static void pixcheck_test_reference_length_must_match_rectangle(ctest_t *test) {
    uint8_t reference[12] = {0};
    pixcheck_request request = pixcheck_refusal_test_crop_request(reference, 12);
    pixcheck_run run;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    request.reference_len = 11;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 4);
    request.reference_len = 13;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 4);
    request.reference_len = 0;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 4);
    request.reference_len = 12;
    request.kind = PIXCHECK_KIND_HASH;
    request.reference = NULL;
    request.reference_len = 999;
    request.tol_pct = 255;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
}

static void pixcheck_test_tolerance_over_100_refused(ctest_t *test) {
    uint8_t reference[12] = {0};
    pixcheck_request request = pixcheck_refusal_test_crop_request(reference, 12);
    pixcheck_run run;
    request.tol_pct = 101;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 5);
    request.tol_pct = 255;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 5);
    request.tol_pct = 100;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    request.tol_pct = 0;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
}

static void pixcheck_test_invalid_kind_refused(ctest_t *test) {
    uint8_t reference[12] = {0};
    pixcheck_request request = pixcheck_refusal_test_hash_request();
    pixcheck_run run;
    request.kind = PIXCHECK_KIND_COUNT;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 8);
    request = pixcheck_refusal_test_crop_request(reference, 12);
    request.kind = PIXCHECK_KIND_COUNT;
    request.reference = NULL;
    request.reference_len = 0;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 8);
    request = pixcheck_refusal_test_crop_request(reference, 12);
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    request = pixcheck_refusal_test_hash_request();
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
}

static void pixcheck_test_row_out_of_order_or_repeated_refused(ctest_t *test) {
    uint8_t row_bytes[12] = {0};
    pixcheck_request request = pixcheck_refusal_test_hash_request();
    pixcheck_row row = {1, row_bytes};
    pixcheck_run run;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 6);
    row.index = 0;
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 6);
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 0);
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 6);
    row.index = 1;
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 6);
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    for (uint32_t index = 0; index <= 3; index++) {
        row.index = index;
        pixcheck_code expected = index <= 2 ? PIXCHECK_OK : PIXCHECK_REFUSED_ROW_ORDER;
        CHECK_EQ_I64(test, pixcheck_feed(&run, &row), expected);
    }
}

static void pixcheck_test_end_before_last_rectangle_row_refused(ctest_t *test) {
    uint8_t row_bytes[12] = {0};
    pixcheck_request request = pixcheck_refusal_test_hash_request();
    pixcheck_row row = {0, row_bytes};
    pixcheck_run run;
    pixcheck_result result;
    request.rect = (pixcheck_rect){1, 1, 2, 2};
    pixcheck_refusal_test_sentinel_result(&result);
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 0);
    row.index = 1;
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 0);
    CHECK_EQ_I64(test, pixcheck_end(&run, &result), 7);
    pixcheck_refusal_test_check_sentinel(test, &result);
    row.index = 2;
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 7);
    CHECK_EQ_I64(test, pixcheck_end(&run, &result), 7);
    pixcheck_refusal_test_check_sentinel(test, &result);
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    CHECK_EQ_I64(test, pixcheck_end(&run, &result), 7);
    pixcheck_refusal_test_check_sentinel(test, &result);
}

static void pixcheck_test_refused_run_stays_refused(ctest_t *test) {
    uint8_t row_bytes[12] = {0};
    pixcheck_request request = pixcheck_refusal_test_hash_request();
    pixcheck_row row = {0, row_bytes};
    pixcheck_run run;
    pixcheck_result result;
    request.rect.width = 0;
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 3);
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 3);
    CHECK_EQ_I64(test, pixcheck_end(&run, &result), 3);
    request = pixcheck_refusal_test_hash_request();
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    row.index = 1;
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 6);
    row.index = 0;
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 6);
    CHECK_EQ_I64(test, pixcheck_end(&run, &result), 6);
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), 0);
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 0);
    CHECK_EQ_I64(test, pixcheck_end(&run, &result), 7);
    CHECK_EQ_I64(test, pixcheck_feed(&run, &row), 7);
    CHECK_EQ_I64(test, pixcheck_end(&run, &result), 7);
}

CTEST_SUITE("pixcheck_refusal",
    {"limits_pinned", pixcheck_test_limits_pinned},
    {"codes_pinned", pixcheck_test_codes_pinned},
    {"null_arguments_refused", pixcheck_test_null_arguments_refused},
    {"frame_over_4096_refused", pixcheck_test_frame_over_4096_refused},
    {"rectangle_empty_or_outside_refused", pixcheck_test_rectangle_empty_or_outside_refused},
    {"rectangle_overflow_zero_frame_and_fit", pixcheck_test_rectangle_overflow_zero_frame_and_fit},
    {"reference_length_must_match_rectangle", pixcheck_test_reference_length_must_match_rectangle},
    {"tolerance_over_100_refused", pixcheck_test_tolerance_over_100_refused},
    {"invalid_kind_refused", pixcheck_test_invalid_kind_refused},
    {"row_out_of_order_or_repeated_refused", pixcheck_test_row_out_of_order_or_repeated_refused},
    {"end_before_last_rectangle_row_refused", pixcheck_test_end_before_last_rectangle_row_refused},
    {"refused_run_stays_refused", pixcheck_test_refused_run_stays_refused})
