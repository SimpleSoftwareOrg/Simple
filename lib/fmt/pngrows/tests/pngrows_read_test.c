#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pngrows/fixture_ancillary.h"
#include "lib/fmt/pngrows/fixture_filters_3x5.h"
#include "lib/fmt/pngrows/fixture_frame_1280x800.h"
#include "lib/fmt/pngrows/fixture_rgb_1x1.h"
#include "lib/fmt/pngrows/fixture_rgba_1x1.h"
#include "lib/fmt/pngrows/fixture_split_idat.h"
#include "lib/fmt/pngrows/pngrows.h"

enum {
    PNGROWS_READ_TEST_CAPTURE_MAX = 128,
    PNGROWS_READ_TEST_FRAME_WIDTH = 1280,
    PNGROWS_READ_TEST_FRAME_RGB = 3840,
    PNGROWS_READ_TEST_FRAME_HALF = 400
};

typedef struct pngrows_read_test_capture_t {
    uint8_t data[PNGROWS_READ_TEST_CAPTURE_MAX];
    size_t length;
    uint32_t calls;
    uint32_t refuse_row;
    bool refuse_enabled;
    bool bad_order;
    bool bad_length;
} pngrows_read_test_capture_t;

typedef struct pngrows_read_test_frame_t {
    uint32_t calls;
    uint32_t row_errors;
    uint32_t length_errors;
    uint32_t pixel_errors;
} pngrows_read_test_frame_t;

static pngrows_work_t pngrows_read_test_work;

static const uint8_t PNGROWS_READ_TEST_FILTER_PIXELS[45] = {
    10, 20, 30, 40, 50, 60, 70, 80, 90,
    11, 22, 33, 44, 55, 66, 77, 88, 99,
    12, 24, 36, 48, 60, 72, 84, 96, 108,
    13, 26, 39, 52, 65, 78, 91, 104, 117,
    14, 28, 42, 56, 70, 84, 98, 112, 126
};

static void pngrows_read_test_capture_reset(pngrows_read_test_capture_t *capture) {
    memset(capture, 0, sizeof *capture);
}

static bool pngrows_read_test_capture_sink(void *context, uint32_t row, const uint8_t *rgb,
                                           size_t length) {
    pngrows_read_test_capture_t *capture = context;
    if (capture->calls != row) {
        capture->bad_order = true;
    }
    capture->calls++;
    if (capture->refuse_enabled && row == capture->refuse_row) {
        return false;
    }
    if (capture->length > PNGROWS_READ_TEST_CAPTURE_MAX ||
        length > PNGROWS_READ_TEST_CAPTURE_MAX - capture->length) {
        capture->bad_length = true;
        return false;
    }
    memcpy(capture->data + capture->length, rgb, length);
    capture->length += length;
    return true;
}

static bool pngrows_read_test_frame_sink(void *context, uint32_t row, const uint8_t *rgb,
                                         size_t length) {
    pngrows_read_test_frame_t *state = context;
    if (row != state->calls) {
        state->row_errors++;
    }
    state->calls++;
    if (length != PNGROWS_READ_TEST_FRAME_RGB) {
        state->length_errors++;
        return true;
    }
    uint8_t first = row < PNGROWS_READ_TEST_FRAME_HALF ? 0x11 : 0xCC;
    uint8_t second = row < PNGROWS_READ_TEST_FRAME_HALF ? 0x22 : 0xBB;
    uint8_t third = row < PNGROWS_READ_TEST_FRAME_HALF ? 0x33 : 0xAA;
    for (size_t offset = 0; offset < length; offset += 3u) {
        if (rgb[offset] != first || rgb[offset + 1u] != second || rgb[offset + 2u] != third) {
            state->pixel_errors++;
        }
    }
    return true;
}

static pngrows_rc_t pngrows_read_test_run(const uint8_t *bytes, size_t length,
                                          const pngrows_request_t *request) {
    return pngrows_read(bytes, length, &pngrows_read_test_work, request);
}

static void pngrows_read_test_decodes_1x1_rgb(ctest_t *test) {
    pngrows_read_test_capture_t capture;
    pngrows_read_test_capture_reset(&capture);
    inflate_rc code = INFLATE_TRUNCATED;
    pngrows_request_t request = {pngrows_read_test_capture_sink, &capture, &code};
    pngrows_rc_t status = pngrows_read_test_run(pngrows_fixture_rgb_1x1,
                                                pngrows_fixture_rgb_1x1_len, &request);
    CHECK_EQ_I64(test, status, PNGROWS_OK);
    CHECK_EQ_I64(test, code, INFLATE_OK);
    CHECK_EQ_U64(test, capture.calls, 1);
    CHECK_EQ_U64(test, capture.length, 3);
    CHECK_EQ_U64(test, capture.data[0], 0x12);
    CHECK_EQ_U64(test, capture.data[1], 0x34);
    CHECK_EQ_U64(test, capture.data[2], 0x56);
    CHECK(test, !capture.bad_order);
    CHECK(test, !capture.bad_length);
}

static void pngrows_read_test_decodes_1x1_rgba_without_alpha(ctest_t *test) {
    pngrows_read_test_capture_t capture;
    pngrows_read_test_capture_reset(&capture);
    inflate_rc code = INFLATE_TRUNCATED;
    pngrows_request_t request = {pngrows_read_test_capture_sink, &capture, &code};
    pngrows_rc_t status = pngrows_read_test_run(pngrows_fixture_rgba_1x1,
                                                pngrows_fixture_rgba_1x1_len, &request);
    CHECK_EQ_I64(test, status, PNGROWS_OK);
    CHECK_EQ_I64(test, code, INFLATE_OK);
    CHECK_EQ_U64(test, capture.calls, 1);
    CHECK_EQ_U64(test, capture.length, 3);
    CHECK_EQ_U64(test, capture.data[0], 0xAB);
    CHECK_EQ_U64(test, capture.data[1], 0xCD);
    CHECK_EQ_U64(test, capture.data[2], 0xEF);
}

static void pngrows_read_test_decodes_all_five_filters(ctest_t *test) {
    pngrows_read_test_capture_t capture;
    pngrows_read_test_capture_reset(&capture);
    inflate_rc code = INFLATE_TRUNCATED;
    pngrows_request_t request = {pngrows_read_test_capture_sink, &capture, &code};
    pngrows_rc_t status = pngrows_read_test_run(pngrows_fixture_filters_3x5,
                                                pngrows_fixture_filters_3x5_len, &request);
    CHECK_EQ_I64(test, status, PNGROWS_OK);
    CHECK_EQ_I64(test, code, INFLATE_OK);
    CHECK_EQ_U64(test, capture.calls, 5);
    CHECK_EQ_U64(test, capture.length, 45);
    CHECK(test, !capture.bad_order);
    CHECK(test, !capture.bad_length);
    CHECK_EQ_MEM(test, capture.data, capture.length, PNGROWS_READ_TEST_FILTER_PIXELS, 45);
}

static void pngrows_read_test_decodes_1280x800_two_colour_frame(ctest_t *test) {
    pngrows_read_test_frame_t state;
    memset(&state, 0, sizeof state);
    inflate_rc code = INFLATE_TRUNCATED;
    pngrows_request_t request = {pngrows_read_test_frame_sink, &state, &code};
    pngrows_rc_t status = pngrows_read_test_run(pngrows_fixture_frame_1280x800,
                                                pngrows_fixture_frame_1280x800_len, &request);
    CHECK_EQ_I64(test, status, PNGROWS_OK);
    CHECK_EQ_I64(test, code, INFLATE_OK);
    CHECK_EQ_U64(test, state.calls, 800);
    CHECK_EQ_U64(test, state.row_errors, 0);
    CHECK_EQ_U64(test, state.length_errors, 0);
    CHECK_EQ_U64(test, state.pixel_errors, 0);
}

static void pngrows_read_test_concatenates_three_idat_chunks(ctest_t *test) {
    pngrows_read_test_capture_t capture;
    pngrows_read_test_capture_reset(&capture);
    inflate_rc code = INFLATE_TRUNCATED;
    pngrows_request_t request = {pngrows_read_test_capture_sink, &capture, &code};
    pngrows_rc_t status = pngrows_read_test_run(pngrows_fixture_split_idat,
                                                pngrows_fixture_split_idat_len, &request);
    CHECK_EQ_I64(test, status, PNGROWS_OK);
    CHECK_EQ_I64(test, code, INFLATE_OK);
    CHECK_EQ_U64(test, capture.calls, 5);
    CHECK_EQ_U64(test, capture.length, 45);
    CHECK_EQ_MEM(test, capture.data, capture.length, PNGROWS_READ_TEST_FILTER_PIXELS, 45);
}

static void pngrows_read_test_skips_ancillary_chunks(ctest_t *test) {
    pngrows_read_test_capture_t capture;
    pngrows_read_test_capture_reset(&capture);
    inflate_rc code = INFLATE_TRUNCATED;
    pngrows_request_t request = {pngrows_read_test_capture_sink, &capture, &code};
    pngrows_rc_t status = pngrows_read_test_run(pngrows_fixture_ancillary,
                                                pngrows_fixture_ancillary_len, &request);
    CHECK_EQ_I64(test, status, PNGROWS_OK);
    CHECK_EQ_I64(test, code, INFLATE_OK);
    CHECK_EQ_U64(test, capture.calls, 1);
    CHECK_EQ_U64(test, capture.length, 3);
    CHECK_EQ_U64(test, capture.data[0], 0x12);
    CHECK_EQ_U64(test, capture.data[1], 0x34);
    CHECK_EQ_U64(test, capture.data[2], 0x56);
}

static void pngrows_read_test_sink_refusal_at_row_two(ctest_t *test) {
    pngrows_read_test_capture_t capture;
    pngrows_read_test_capture_reset(&capture);
    capture.refuse_enabled = true;
    capture.refuse_row = 2;
    inflate_rc code = INFLATE_OK;
    pngrows_request_t request = {pngrows_read_test_capture_sink, &capture, &code};
    pngrows_rc_t status = pngrows_read_test_run(pngrows_fixture_filters_3x5,
                                                pngrows_fixture_filters_3x5_len, &request);
    CHECK_EQ_I64(test, status, PNGROWS_SINK_REFUSED);
    CHECK_EQ_U64(test, capture.calls, 3);
    CHECK_EQ_U64(test, capture.length, 18);
    CHECK(test, !capture.bad_order);
    CHECK(test, !capture.bad_length);
}

static void pngrows_read_test_refuses_argument(ctest_t *test) {
    pngrows_read_test_capture_t capture;
    pngrows_read_test_capture_reset(&capture);
    inflate_rc code = INFLATE_OK;
    pngrows_request_t request = {pngrows_read_test_capture_sink, &capture, &code};
    pngrows_request_t no_sink = {NULL, &capture, &code};
    pngrows_request_t no_code = {pngrows_read_test_capture_sink, &capture, NULL};
    CHECK_EQ_I64(test, pngrows_read(NULL, 0, &pngrows_read_test_work, &request), PNGROWS_ARG);
    CHECK_EQ_I64(test, pngrows_read(pngrows_fixture_rgb_1x1, pngrows_fixture_rgb_1x1_len, NULL,
                                    &request), PNGROWS_ARG);
    CHECK_EQ_I64(test, pngrows_read(pngrows_fixture_rgb_1x1, pngrows_fixture_rgb_1x1_len,
                                    &pngrows_read_test_work, NULL), PNGROWS_ARG);
    CHECK_EQ_I64(test, pngrows_read(pngrows_fixture_rgb_1x1, pngrows_fixture_rgb_1x1_len,
                                    &pngrows_read_test_work, &no_sink), PNGROWS_ARG);
    CHECK_EQ_I64(test, pngrows_read(pngrows_fixture_rgb_1x1, pngrows_fixture_rgb_1x1_len,
                                    &pngrows_read_test_work, &no_code), PNGROWS_ARG);
}

CTEST_SUITE("pngrows_read",
    {"pngrows_read_test_decodes_1x1_rgb", pngrows_read_test_decodes_1x1_rgb},
    {"pngrows_read_test_decodes_1x1_rgba_without_alpha", pngrows_read_test_decodes_1x1_rgba_without_alpha},
    {"pngrows_read_test_decodes_all_five_filters", pngrows_read_test_decodes_all_five_filters},
    {"pngrows_read_test_decodes_1280x800_two_colour_frame", pngrows_read_test_decodes_1280x800_two_colour_frame},
    {"pngrows_read_test_concatenates_three_idat_chunks", pngrows_read_test_concatenates_three_idat_chunks},
    {"pngrows_read_test_skips_ancillary_chunks", pngrows_read_test_skips_ancillary_chunks},
    {"pngrows_read_test_sink_refusal_at_row_two", pngrows_read_test_sink_refusal_at_row_two},
    {"pngrows_read_test_refuses_argument", pngrows_read_test_refuses_argument})
