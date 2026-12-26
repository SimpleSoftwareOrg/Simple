#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/nodelink/nodepipe.h"

enum { STREAM_FRAMES = 3, STREAM_BYTES = STREAM_FRAMES * NODEFRAME_MOST_BYTES };

static unsigned char stream[STREAM_BYTES];
static uint32_t stream_ends[STREAM_FRAMES];
static nodepipe pipe_under_test;

static uint32_t pipe_put(uint32_t place, const nodeframe_body *body) {
    uint32_t len = 0;
    (void)nodeframe_write(stream + place, &len, body);
    return place + len;
}

static void pipe_stream(void) {
    static struct {
        nodework_report report;
        nodework_seen seen[NODEWORK_TRIES_MOST];
    } full = {.report = {.number = 7, .node = 3, .count = NODEWORK_TRIES_MOST}};
    const nodework_beat beat = {.starts = 4, .own_ms = 77, .node = 2};
    const nodework_refused refused = {.key = {.seq = 5, .cluster = 1, .epoch = 1}, .reason = NODEWORK_CLOSED};
    for (uint32_t index = 0; index < NODEWORK_TRIES_MOST; index++) {
        full.seen[index].key = (nodework_key){.seq = index + 1u, .cluster = 1, .epoch = 1};
        full.seen[index].phase = NODEWORK_RUNNING;
    }
    memset(&pipe_under_test, 0, sizeof pipe_under_test);
    stream_ends[0] = pipe_put(0, &(nodeframe_body){(const unsigned char *)&beat, sizeof beat, NODEFRAME_BEAT});
    stream_ends[1] = pipe_put(stream_ends[0], &(nodeframe_body){(const unsigned char *)&full, sizeof full, NODEFRAME_REPORT});
    stream_ends[2] = pipe_put(stream_ends[1],
                              &(nodeframe_body){(const unsigned char *)&refused, sizeof refused, NODEFRAME_REFUSED});
}

static uint32_t pipe_drain(ctest_t *test, uint32_t frames) {
    uint32_t start = frames == 0u ? 0u : stream_ends[frames - 1u];
    uint32_t len = 0;
    const unsigned char *frame = nodepipe_frame(&pipe_under_test, &len);
    nodeframe_body body;
    if (frame == NULL) {
        CHECK_EQ_U64(test, len, 0u);
        return frames;
    }
    CHECK(test, frames < STREAM_FRAMES);
    if (frames < STREAM_FRAMES) {
        CHECK_EQ_MEM(test, frame, len, stream + start, stream_ends[frames] - start);
        CHECK(test, nodeframe_read(frame, len, &body) == NODEFRAME_OK);
    }
    nodepipe_next(&pipe_under_test);
    return frames + 1u;
}

static uint32_t pipe_feed(ctest_t *test, uint32_t piece) {
    uint32_t frames = 0;
    for (uint32_t place = 0; place < stream_ends[STREAM_FRAMES - 1];) {
        uint32_t left = stream_ends[STREAM_FRAMES - 1] - place;
        uint32_t used = 0;
        CHECK(test, nodepipe_add(&pipe_under_test, stream + place, left < piece ? left : piece, &used));
        CHECK(test, used > 0u);
        if (used == 0u) {
            return frames;
        }
        place += used;
        frames = pipe_drain(test, frames);
    }
    return frames;
}

static void t_any_pieces(ctest_t *test) {
    const uint32_t pieces[] = {1, 3, 7, 8, 56, 57, 1000, STREAM_BYTES};
    for (size_t index = 0; index < sizeof pieces / sizeof pieces[0]; index++) {
        pipe_stream();
        CHECK_EQ_U64(test, stream_ends[1] - stream_ends[0], 3144u);
        CHECK_EQ_U64(test, pipe_feed(test, pieces[index]), STREAM_FRAMES);
        CHECK_EQ_U64(test, pipe_under_test.have, 0u);
    }
}

static void t_whole_frame_stays(ctest_t *test) {
    uint32_t used = 1;
    uint32_t len = 0;
    pipe_stream();
    CHECK(test, nodepipe_add(&pipe_under_test, stream, stream_ends[2], &used));
    CHECK_EQ_U64(test, used, stream_ends[0]);
    CHECK(test, nodepipe_add(&pipe_under_test, stream + used, 100, &used));
    CHECK_EQ_U64(test, used, 0u);
    CHECK(test, nodepipe_frame(&pipe_under_test, &len) != NULL);
    CHECK_EQ_U64(test, len, stream_ends[0]);
}

static void t_next_keeps_a_part(ctest_t *test) {
    uint32_t used = 0;
    uint32_t len = 0;
    pipe_stream();
    CHECK(test, nodepipe_add(&pipe_under_test, stream, 20, &used));
    nodepipe_next(&pipe_under_test);
    CHECK(test, nodepipe_add(&pipe_under_test, NULL, 0, &used));
    CHECK_EQ_U64(test, used, 0u);
    CHECK(test, nodepipe_add(&pipe_under_test, stream + 20, stream_ends[0] - 20u, &used));
    CHECK(test, nodepipe_frame(&pipe_under_test, &len) != NULL);
}

static bool pipe_takes_length(uint32_t length, uint32_t piece) {
    unsigned char bytes[16] = {0};
    uint32_t used = 0;
    bool taken = true;
    memcpy(bytes, &length, sizeof length);
    memset(&pipe_under_test, 0, sizeof pipe_under_test);
    for (uint32_t place = 0; place < 4u && taken; place += piece) {
        taken = nodepipe_add(&pipe_under_test, bytes + place, piece, &used);
    }
    return taken;
}

static void t_impossible_length(ctest_t *test) {
    const uint32_t bad[] = {0, 1, 4, 7, 4097, 65536, UINT32_MAX};
    uint32_t len = 1;
    uint32_t used = 1;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !pipe_takes_length(bad[index], 1));
        CHECK(test, !pipe_takes_length(bad[index], 16));
        CHECK_EQ_U64(test, pipe_under_test.have, 4u);
        nodepipe_next(&pipe_under_test);
        CHECK(test, !nodepipe_add(&pipe_under_test, stream, 16, &used));
        CHECK_EQ_U64(test, used, 0u);
        CHECK(test, nodepipe_frame(&pipe_under_test, &len) == NULL);
    }
    CHECK(test, pipe_takes_length(8, 1));
    CHECK(test, pipe_takes_length(4096, 1));
    CHECK(test, pipe_takes_length(4096, 16));
}

CTEST_SUITE("nodepipe",
            {"a_frame_in_any_pieces_is_the_same_frame", t_any_pieces},
            {"a_whole_frame_stays_until_next", t_whole_frame_stays},
            {"next_keeps_a_frame_that_is_not_whole", t_next_keeps_a_part},
            {"an_impossible_length_is_an_error", t_impossible_length})
