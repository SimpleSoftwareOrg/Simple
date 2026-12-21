#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pixcheck/pixcheck.h"
#include "lib/fmt/sha256/sha256.h"

typedef struct pixcheck_test_frame {
    const uint8_t *bytes;
    uint32_t width;
    uint32_t height;
} pixcheck_test_frame;

static const uint8_t PIXCHECK_TEST_TWO_BY_TWO_FRAME[] = {
    10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120,
    11, 21, 31, 41, 51, 61, 71, 81, 91, 101, 111, 121,
    12, 22, 32, 42, 52, 62, 72, 82, 92, 102, 112, 122
};

static const uint8_t PIXCHECK_TEST_TWO_BY_TWO_BYTES[] = {
    41, 51, 61, 71, 81, 91, 42, 52, 62, 72, 82, 92
};

static const uint8_t PIXCHECK_TEST_TWO_BY_TWO_DIGEST[] = {
    0x80, 0x90, 0xea, 0x18, 0x12, 0x7f, 0x12, 0x71,
    0x5c, 0xf2, 0x95, 0x7f, 0x28, 0xe8, 0xfd, 0x52,
    0x51, 0x44, 0x90, 0xf4, 0x02, 0xc0, 0x80, 0x47,
    0xda, 0x26, 0x61, 0x69, 0xdc, 0xf7, 0xfd, 0x01
};

static const pixcheck_rect PIXCHECK_TEST_EDGE_RECTS[] = {
    {0, 0, 3, 2},
    {5, 0, 3, 2},
    {0, 4, 3, 2},
    {5, 4, 3, 2},
    {2, 0, 3, 2},
    {2, 4, 3, 2},
    {0, 2, 3, 2},
    {5, 2, 3, 2}
};

static void pixcheck_test_hash_fill_frame(uint8_t *bytes, uint32_t width, uint32_t height) {
    size_t total = (size_t)width * (size_t)height * (size_t)PIXCHECK_RGB_CHANNELS;
    for (size_t index = 0; index < total; index++) {
        bytes[index] = (uint8_t)((index * 37u + 11u) & 255u);
    }
}

static pixcheck_code pixcheck_test_hash_apply(const pixcheck_request *request, const uint8_t *frame,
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

static void pixcheck_test_hash_expected_bytes(const pixcheck_test_frame *frame, const pixcheck_rect *rect,
                                              uint8_t *expected) {
    size_t offset = 0;
    for (uint32_t row = 0; row < rect->height; row++) {
        for (uint32_t column = 0; column < rect->width; column++) {
            size_t location = ((size_t)(rect->top + row) * (size_t)frame->width + (size_t)(rect->left + column)) *
                        (size_t)PIXCHECK_RGB_CHANNELS;
            for (size_t channel = 0; channel < (size_t)PIXCHECK_RGB_CHANNELS; channel++) {
                expected[offset] = frame->bytes[location + channel];
                offset++;
            }
        }
    }
}

static void pixcheck_test_hash_matches_sha256(ctest_t *test, const pixcheck_test_frame *frame,
                                              const pixcheck_rect *rect, uint8_t *expected) {
    pixcheck_request request = {.frame_width = frame->width, .frame_height = frame->height, .rect = *rect,
                                .kind = PIXCHECK_KIND_HASH};
    uint8_t digest[PIXCHECK_DIGEST_BYTES];
    pixcheck_result result;
    size_t length = (size_t)rect->width * (size_t)rect->height * (size_t)PIXCHECK_RGB_CHANNELS;
    pixcheck_test_hash_expected_bytes(frame, rect, expected);
    CHECK(test, sha256_of(expected, length, digest));
    CHECK_EQ_I64(test, pixcheck_test_hash_apply(&request, frame->bytes, &result), PIXCHECK_OK);
    CHECK(test, pixcheck_digest_equal(result.digest, digest));
    CHECK_EQ_U64(test, result.differing, 0);
    CHECK(test, !result.match);
}

static void pixcheck_test_hash_known_two_by_two_digest(ctest_t *test) {
    pixcheck_test_frame frame = {PIXCHECK_TEST_TWO_BY_TWO_FRAME, 4, 3};
    pixcheck_request request = {.frame_width = 4, .frame_height = 3, .rect = {1, 1, 2, 2}, .kind = PIXCHECK_KIND_HASH};
    uint8_t digest[PIXCHECK_DIGEST_BYTES];
    pixcheck_result result;
    CHECK(test, sha256_of(PIXCHECK_TEST_TWO_BY_TWO_BYTES, sizeof PIXCHECK_TEST_TWO_BY_TWO_BYTES, digest));
    CHECK(test, pixcheck_digest_equal(digest, PIXCHECK_TEST_TWO_BY_TWO_DIGEST));
    CHECK_EQ_I64(test, pixcheck_test_hash_apply(&request, frame.bytes, &result), PIXCHECK_OK);
    CHECK(test, pixcheck_digest_equal(result.digest, digest));
    CHECK(test, pixcheck_digest_equal(result.digest, PIXCHECK_TEST_TWO_BY_TWO_DIGEST));
    CHECK_EQ_MEM(test, result.digest, sizeof result.digest, PIXCHECK_TEST_TWO_BY_TWO_DIGEST,
                 sizeof PIXCHECK_TEST_TWO_BY_TWO_DIGEST);
    CHECK_EQ_U64(test, sizeof(pixcheck_run), 224);
}

static void pixcheck_test_hash_rectangles_at_every_edge_and_corner(ctest_t *test) {
    static uint8_t frame_bytes[8u * 6u * 3u];
    static uint8_t expected[8u * 6u * 3u];
    pixcheck_test_frame frame = {frame_bytes, 8, 6};
    pixcheck_test_hash_fill_frame(frame_bytes, 8, 6);
    for (size_t index = 0; index < sizeof PIXCHECK_TEST_EDGE_RECTS / sizeof PIXCHECK_TEST_EDGE_RECTS[0]; index++) {
        pixcheck_test_hash_matches_sha256(test, &frame, &PIXCHECK_TEST_EDGE_RECTS[index], expected);
    }
}

static void pixcheck_test_hash_ignores_pixels_outside_rectangle(ctest_t *test) {
    static uint8_t frame_bytes[4u * 5u * 3u];
    static uint8_t expected[4u * 5u * 3u];
    pixcheck_test_frame frame = {frame_bytes, 4, 5};
    pixcheck_rect rect = {1, 1, 2, 2};
    pixcheck_request request = {.frame_width = 4, .frame_height = 5, .rect = {1, 1, 2, 2}, .kind = PIXCHECK_KIND_HASH};
    uint8_t digest[PIXCHECK_DIGEST_BYTES];
    pixcheck_result result;
    pixcheck_test_hash_fill_frame(frame_bytes, 4, 5);
    pixcheck_test_hash_expected_bytes(&frame, &rect, expected);
    CHECK(test, sha256_of(expected, 12, digest));
    memset(frame_bytes, 0xEE, 12u);
    memset(frame_bytes + 4u * 12u, 0xDD, 12u);
    for (uint32_t row_index = 1; row_index <= 2; row_index++) {
        memset(frame_bytes + (size_t)row_index * 12u, 0xCC, 3u);
        memset(frame_bytes + (size_t)row_index * 12u + 9u, 0xBB, 3u);
    }
    CHECK_EQ_I64(test, pixcheck_test_hash_apply(&request, frame_bytes, &result), PIXCHECK_OK);
    CHECK(test, pixcheck_digest_equal(result.digest, digest));
}

static void pixcheck_test_hash_end_after_last_rectangle_row(ctest_t *test) {
    static uint8_t frame_bytes[4u * 5u * 3u];
    static uint8_t expected[4u * 5u * 3u];
    pixcheck_test_frame frame = {frame_bytes, 4, 5};
    pixcheck_rect rect = {1, 1, 2, 2};
    pixcheck_request request = {.frame_width = 4, .frame_height = 5, .rect = {1, 1, 2, 2}, .kind = PIXCHECK_KIND_HASH};
    uint8_t digest[PIXCHECK_DIGEST_BYTES];
    pixcheck_run run;
    pixcheck_result result;
    pixcheck_test_hash_fill_frame(frame_bytes, 4, 5);
    pixcheck_test_hash_expected_bytes(&frame, &rect, expected);
    CHECK(test, sha256_of(expected, 12, digest));
    CHECK_EQ_I64(test, pixcheck_begin(&run, &request), PIXCHECK_OK);
    for (uint32_t index = 0; index < 3; index++) {
        pixcheck_row row = {index, frame_bytes + (size_t)index * 12u};
        CHECK_EQ_I64(test, pixcheck_feed(&run, &row), PIXCHECK_OK);
    }
    CHECK_EQ_I64(test, pixcheck_end(&run, &result), PIXCHECK_OK);
    CHECK(test, pixcheck_digest_equal(result.digest, digest));
    CHECK_EQ_I64(test, pixcheck_feed(&run, &(pixcheck_row){3, frame_bytes}), PIXCHECK_REFUSED_ROW_ORDER);
}

static void pixcheck_test_hash_full_hd_frame(ctest_t *test) {
    static uint8_t frame_bytes[1280u * 800u * 3u];
    uint8_t expected[PIXCHECK_DIGEST_BYTES];
    pixcheck_request request = {.frame_width = 1280, .frame_height = 800, .rect = {0, 0, 1280, 800},
                                .kind = PIXCHECK_KIND_HASH};
    pixcheck_result result;
    pixcheck_test_hash_fill_frame(frame_bytes, 1280, 800);
    CHECK(test, sha256_of(frame_bytes, sizeof frame_bytes, expected));
    CHECK_EQ_I64(test, pixcheck_test_hash_apply(&request, frame_bytes, &result), PIXCHECK_OK);
    CHECK(test, pixcheck_digest_equal(result.digest, expected));
}

static void pixcheck_test_digest_equal_accepts_only_same_digest(ctest_t *test) {
    uint8_t reference[PIXCHECK_DIGEST_BYTES];
    uint8_t altered[PIXCHECK_DIGEST_BYTES];
    memset(reference, 0x5A, sizeof reference);
    memcpy(altered, reference, sizeof altered);
    CHECK(test, pixcheck_digest_equal(reference, reference));
    CHECK(test, pixcheck_digest_equal(reference, altered));
    for (size_t index = 0; index < sizeof reference; index++) {
        altered[index] = (uint8_t)(altered[index] ^ 0x01u);
        CHECK(test, !pixcheck_digest_equal(reference, altered));
        altered[index] = (uint8_t)(altered[index] ^ 0x01u);
    }
    CHECK(test, !pixcheck_digest_equal(NULL, reference));
    CHECK(test, !pixcheck_digest_equal(reference, NULL));
    CHECK(test, !pixcheck_digest_equal(NULL, NULL));
}

CTEST_SUITE("pixcheck_hash",
    {"known_two_by_two_digest", pixcheck_test_hash_known_two_by_two_digest},
    {"rectangles_at_every_edge_and_corner", pixcheck_test_hash_rectangles_at_every_edge_and_corner},
    {"ignores_pixels_outside_rectangle", pixcheck_test_hash_ignores_pixels_outside_rectangle},
    {"end_after_last_rectangle_row", pixcheck_test_hash_end_after_last_rectangle_row},
    {"full_hd_frame", pixcheck_test_hash_full_hd_frame},
    {"digest_equal_accepts_only_same_digest", pixcheck_test_digest_equal_accepts_only_same_digest})
