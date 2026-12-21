#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pixcheck/pixcheck.h"

static pixcheck_code pixcheck_crop_test_apply(const pixcheck_request *request, const uint8_t *frame,
                                             pixcheck_result *result) {
    pixcheck_run run;
    pixcheck_code status = pixcheck_begin(&run, request);
    if (status != PIXCHECK_OK) {
        return status;
    }
    size_t stride = (size_t)request->frame_width * (size_t)PIXCHECK_RGB_CHANNELS;
    for (uint32_t index = 0; index < request->frame_height; index++) {
        pixcheck_row row = {index, frame + (size_t)index * stride};
        status = pixcheck_feed(&run, &row);
        if (status != PIXCHECK_OK) {
            return status;
        }
    }
    return pixcheck_end(&run, result);
}

static void pixcheck_crop_test_paint_rect(uint8_t *frame, uint32_t frame_width, pixcheck_rect rect,
                                          const uint8_t *reference) {
    for (uint32_t row = 0; row < rect.height; row++) {
        for (uint32_t column = 0; column < rect.width; column++) {
            size_t destination = ((size_t)(rect.top + row) * (size_t)frame_width +
                                  (size_t)(rect.left + column)) * (size_t)PIXCHECK_RGB_CHANNELS;
            size_t source = ((size_t)row * (size_t)rect.width + (size_t)column) *
                            (size_t)PIXCHECK_RGB_CHANNELS;
            memcpy(frame + destination, reference + source, (size_t)PIXCHECK_RGB_CHANNELS);
        }
    }
}

static void pixcheck_test_crop_delta_equal_not_differing(ctest_t *test) {
    uint8_t reference[3] = {100u, 100u, 100u};
    uint8_t frame[3] = {100u, 100u, 100u};
    pixcheck_request request = {.frame_width = 1, .frame_height = 1, .rect = {0, 0, 1, 1},
                                .kind = PIXCHECK_KIND_CROP, .reference = reference, .reference_len = 3,
                                .delta = 10, .tol_pct = 0};
    pixcheck_result result;
    for (size_t channel = 0; channel < 3; channel++) {
        frame[0] = 100u;
        frame[1] = 100u;
        frame[2] = 100u;
        frame[channel] = 110u;
        CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
        CHECK_EQ_U64(test, result.differing, 0);
        CHECK(test, result.match);
        frame[channel] = 90u;
        CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
        CHECK_EQ_U64(test, result.differing, 0);
        CHECK(test, result.match);
    }
}

static void pixcheck_test_crop_delta_plus_one_differs(ctest_t *test) {
    uint8_t reference[3] = {100u, 100u, 100u};
    uint8_t frame[3] = {100u, 100u, 100u};
    pixcheck_request request = {.frame_width = 1, .frame_height = 1, .rect = {0, 0, 1, 1},
                                .kind = PIXCHECK_KIND_CROP, .reference = reference, .reference_len = 3,
                                .delta = 10, .tol_pct = 0};
    pixcheck_result result;
    for (size_t channel = 0; channel < 3; channel++) {
        frame[0] = 100u;
        frame[1] = 100u;
        frame[2] = 100u;
        frame[channel] = 111u;
        CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
        CHECK_EQ_U64(test, result.differing, 1);
        CHECK(test, !result.match);
        frame[channel] = 89u;
        CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
        CHECK_EQ_U64(test, result.differing, 1);
        CHECK(test, !result.match);
    }
}

static void pixcheck_test_crop_delta_extremes(ctest_t *test) {
    uint8_t reference[3] = {0u, 0u, 0u};
    uint8_t frame[3] = {255u, 254u, 253u};
    pixcheck_request request = {.frame_width = 1, .frame_height = 1, .rect = {0, 0, 1, 1},
                                .kind = PIXCHECK_KIND_CROP, .reference = reference, .reference_len = 3,
                                .delta = 254, .tol_pct = 0};
    pixcheck_result result;
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 1);
    CHECK(test, !result.match);
    request.delta = 255;
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 0);
    CHECK(test, result.match);
    request.delta = 0;
    frame[0] = 1u;
    frame[1] = 0u;
    frame[2] = 0u;
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 1);
    CHECK(test, !result.match);
}

static void pixcheck_test_crop_tolerance_zero_one_differing(ctest_t *test) {
    uint8_t reference[12];
    uint8_t frame[12];
    pixcheck_request request = {.frame_width = 2, .frame_height = 2, .rect = {0, 0, 2, 2},
                                .kind = PIXCHECK_KIND_CROP, .reference = reference, .reference_len = 12,
                                .delta = 0, .tol_pct = 0};
    pixcheck_result result;
    memset(reference, 100, sizeof reference);
    memset(frame, 100, sizeof frame);
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 0);
    CHECK(test, result.match);
    frame[3] = 101u;
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 1);
    CHECK(test, !result.match);
}

static void pixcheck_test_crop_tolerance_boundary_both_sides(ctest_t *test) {
    static uint8_t reference[300];
    static uint8_t frame[300];
    pixcheck_request request = {.frame_width = 10, .frame_height = 10, .rect = {0, 0, 10, 10},
                                .kind = PIXCHECK_KIND_CROP, .reference = reference, .reference_len = 300,
                                .delta = 0, .tol_pct = 5};
    pixcheck_result result;
    memset(reference, 100, sizeof reference);
    memset(frame, 100, sizeof frame);
    for (size_t pixel = 0; pixel < 5; pixel++) {
        frame[pixel * 3] = 101u;
    }
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 5);
    CHECK(test, result.match);
    frame[5 * 3] = 101u;
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 6);
    CHECK(test, !result.match);
}

static void pixcheck_test_crop_tolerance_hundred_all_differing(ctest_t *test) {
    static uint8_t reference[300];
    static uint8_t frame[300];
    pixcheck_request request = {.frame_width = 10, .frame_height = 10, .rect = {0, 0, 10, 10},
                                .kind = PIXCHECK_KIND_CROP, .reference = reference, .reference_len = 300,
                                .delta = 0, .tol_pct = 100};
    pixcheck_result result;
    memset(reference, 100, sizeof reference);
    memset(frame, 101, sizeof frame);
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 100);
    CHECK(test, result.match);
    request.tol_pct = 99;
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 100);
    CHECK(test, !result.match);
}

static void pixcheck_test_crop_rectangle_offset_aligns_reference(ctest_t *test) {
    static uint8_t reference[18];
    static uint8_t frame[6u * 4u * 3u];
    pixcheck_rect rect = {2, 1, 3, 2};
    pixcheck_request request = {.frame_width = 6, .frame_height = 4, .rect = {2, 1, 3, 2},
                                .kind = PIXCHECK_KIND_CROP, .reference = reference, .reference_len = 18,
                                .delta = 0, .tol_pct = 0};
    pixcheck_result result;
    memset(reference, 200, sizeof reference);
    memset(frame, 10, sizeof frame);
    pixcheck_crop_test_paint_rect(frame, 6, rect, reference);
    memset(frame + (1u * 6u + 1u) * 3u, 200, 3u);
    memset(frame + (0u * 6u + 2u) * 3u, 200, 3u);
    memset(frame + (1u * 6u + 5u) * 3u, 200, 3u);
    memset(frame + (3u * 6u + 2u) * 3u, 200, 3u);
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 0);
    CHECK(test, result.match);
    frame[(2u * 6u + 4u) * 3u] = 201u;
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 1);
    CHECK(test, !result.match);
}

static void pixcheck_test_crop_full_hd_frame(ctest_t *test) {
    static uint8_t frame[1280u * 800u * 3u];
    static uint8_t reference[1280u * 800u * 3u];
    pixcheck_request request = {.frame_width = 1280, .frame_height = 800, .rect = {0, 0, 1280, 800},
                                .kind = PIXCHECK_KIND_CROP, .reference = reference, .reference_len = sizeof reference,
                                .delta = 0, .tol_pct = 0};
    pixcheck_result result;
    memset(frame, 0x7F, sizeof frame);
    memset(reference, 0x7F, sizeof reference);
    frame[sizeof frame - 1u] = 0x80u;
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 1);
    CHECK(test, !result.match);
    request.tol_pct = 100;
    CHECK_EQ_I64(test, pixcheck_crop_test_apply(&request, frame, &result), 0);
    CHECK_EQ_U64(test, result.differing, 1);
    CHECK(test, result.match);
}

CTEST_SUITE("pixcheck_crop",
    {"delta_equal_not_differing", pixcheck_test_crop_delta_equal_not_differing},
    {"delta_plus_one_differs", pixcheck_test_crop_delta_plus_one_differs},
    {"delta_extremes", pixcheck_test_crop_delta_extremes},
    {"tolerance_zero_one_differing", pixcheck_test_crop_tolerance_zero_one_differing},
    {"tolerance_boundary_both_sides", pixcheck_test_crop_tolerance_boundary_both_sides},
    {"tolerance_hundred_all_differing", pixcheck_test_crop_tolerance_hundred_all_differing},
    {"rectangle_offset_aligns_reference", pixcheck_test_crop_rectangle_offset_aligns_reference},
    {"full_hd_frame", pixcheck_test_crop_full_hd_frame})
