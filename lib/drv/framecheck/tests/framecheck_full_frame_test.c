#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/framecheck/fixture_frame_1280x800.h"
#include "lib/drv/framecheck/tests/kit.h"
#include "lib/fmt/sha256/sha256.h"

enum {
    FRAMECHECK_TEST_WIDTH = 1280,
    FRAMECHECK_TEST_HEIGHT = 800,
    FRAMECHECK_TEST_HALF = 400,
    FRAMECHECK_TEST_FRAME_BYTES = FRAMECHECK_TEST_WIDTH * FRAMECHECK_TEST_HEIGHT * 3
};

static unsigned char framecheck_test_decoded[FRAMECHECK_TEST_FRAME_BYTES];

static void framecheck_test_fill_frame(unsigned char *frame) {
    for (size_t row = 0u; row < FRAMECHECK_TEST_HEIGHT; row++) {
        unsigned char first = row < FRAMECHECK_TEST_HALF ? 0x11u : 0xCCu;
        unsigned char second = row < FRAMECHECK_TEST_HALF ? 0x22u : 0xBBu;
        unsigned char third = row < FRAMECHECK_TEST_HALF ? 0x33u : 0xAAu;
        unsigned char *line = frame + row * (size_t)FRAMECHECK_TEST_WIDTH * 3u;
        for (size_t pixel = 0u; pixel < FRAMECHECK_TEST_WIDTH; pixel++) {
            line[pixel * 3u] = first;
            line[pixel * 3u + 1u] = second;
            line[pixel * 3u + 2u] = third;
        }
    }
}

static void t_framecheck_full_frame_hash_matches(ctest_t *test) {
    unsigned char frame_hash[FRAMECHECK_HASH_BYTES];
    unsigned char expected[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    framecheck_kit_reset();
    CHECK(test, framecheck_kit_start());
    CHECK(test, framecheck_kit_store_bytes(framecheck_fixture_frame_1280x800,
                                           framecheck_fixture_frame_1280x800_len, frame_hash));
    framecheck_test_fill_frame(framecheck_test_decoded);
    CHECK(test, sha256_of(framecheck_test_decoded, sizeof framecheck_test_decoded, expected));
    framecheck_kit_fill_wanted(&wanted, 301u, frame_hash, expected);
    wanted.left = 0u;
    wanted.top = 0u;
    wanted.width = FRAMECHECK_TEST_WIDTH;
    wanted.height = FRAMECHECK_TEST_HEIGHT;
    wanted.kind = FRAMECHECK_KIND_HASH;
    CHECK(test, framecheck_kit_push_wanted(&wanted));
    CHECK(test, framecheck_kit_run());
    CHECK_EQ_U64(test, framecheck_kit_state()->count, 1u);
    CHECK_EQ_U64(test, framecheck_kit_state()->events[0].len, FRAMECHECK_DONE_BYTES);
    framecheck_done done;
    memcpy(&done, framecheck_kit_state()->events[0].payload, sizeof done);
    CHECK_EQ_U64(test, done.request_num, 301u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_MATCH);
    CHECK_EQ_U64(test, done.differing, 0u);
    CHECK_EQ_MEM(test, done.digest, sizeof done.digest, expected, sizeof expected);
}

CTEST_SUITE("framecheck_full_frame",
            {"framecheck_full_frame_hash_matches", t_framecheck_full_frame_hash_matches})
