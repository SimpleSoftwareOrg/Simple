#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/framecheck/tests/kit.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/drv/framecheck/fixture_rgb_1x1.h"

static const uint8_t framecheck_test_rgb[3] = {0x12u, 0x34u, 0x56u};
static const uint8_t framecheck_test_other_rgb[3] = {0x12u, 0x34u, 0x57u};
static const unsigned char framecheck_test_zero_hash[FRAMECHECK_HASH_BYTES] = {0};

static framecheck framecheck_test_init_driver;

static bool framecheck_test_setup(ctest_t *test, unsigned char frame_hash[FRAMECHECK_HASH_BYTES]) {
    framecheck_kit_reset();
    CHECK(test, framecheck_kit_start());
    bool stored = framecheck_kit_store_bytes(framecheck_fixture_rgb_1x1,
                                             framecheck_fixture_rgb_1x1_len, frame_hash);
    CHECK(test, stored);
    return stored;
}

static void framecheck_test_raw(ctest_t *test, const framecheck_wanted *wanted, bool again) {
    CHECK(test, framecheck_kit_deliver_raw(KIT_OUT_WANTED, wanted, (uint32_t)sizeof *wanted, again));
    CHECK(test, framecheck_kit_run());
}

static void framecheck_test_push(ctest_t *test, const framecheck_wanted *wanted) {
    CHECK(test, framecheck_kit_push_wanted(wanted));
    CHECK(test, framecheck_kit_run());
}

static framecheck_done framecheck_test_done(ctest_t *test, uint32_t index) {
    framecheck_done done;
    const kit_panel_state *state = framecheck_kit_state();
    memset(&done, 0, sizeof done);
    CHECK(test, index < state->count);
    if (index < state->count) {
        CHECK_EQ_U64(test, state->events[index].kind, KIT_IN_DONE);
        CHECK_EQ_U64(test, state->events[index].len, FRAMECHECK_DONE_BYTES);
        memcpy(&done, state->events[index].payload, sizeof done);
    }
    return done;
}

static void framecheck_test_rect_1x1(framecheck_wanted *wanted) {
    wanted->left = 0u;
    wanted->top = 0u;
    wanted->width = 1u;
    wanted->height = 1u;
    wanted->tol_pct = 0u;
    wanted->delta = 0u;
}

static void t_framecheck_hash_match_returns_digest(ctest_t *test) {
    unsigned char frame_hash[FRAMECHECK_HASH_BYTES];
    unsigned char expected[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    if (!framecheck_test_setup(test, frame_hash)) {
        return;
    }
    CHECK(test, sha256_of(framecheck_test_rgb, sizeof framecheck_test_rgb, expected));
    framecheck_kit_fill_wanted(&wanted, 101u, frame_hash, expected);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = FRAMECHECK_KIND_HASH;
    framecheck_test_push(test, &wanted);
    CHECK_EQ_U64(test, framecheck_kit_state()->count, 1u);
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 101u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_MATCH);
    CHECK_EQ_U64(test, done.differing, 0u);
    CHECK_EQ_MEM(test, done.digest, sizeof done.digest, expected, sizeof expected);
}

static void t_framecheck_hash_no_match_still_returns_digest(ctest_t *test) {
    unsigned char frame_hash[FRAMECHECK_HASH_BYTES];
    unsigned char expected[FRAMECHECK_HASH_BYTES];
    unsigned char other[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    if (!framecheck_test_setup(test, frame_hash)) {
        return;
    }
    CHECK(test, sha256_of(framecheck_test_rgb, sizeof framecheck_test_rgb, expected));
    CHECK(test, sha256_of(framecheck_test_other_rgb, sizeof framecheck_test_other_rgb, other));
    framecheck_kit_fill_wanted(&wanted, 102u, frame_hash, other);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = FRAMECHECK_KIND_HASH;
    framecheck_test_push(test, &wanted);
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 102u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_NO_MATCH);
    CHECK_EQ_U64(test, done.differing, 0u);
    CHECK_EQ_MEM(test, done.digest, sizeof done.digest, expected, sizeof expected);
}

static void t_framecheck_crop_match_reports_no_differing(ctest_t *test) {
    unsigned char frame_hash[FRAMECHECK_HASH_BYTES];
    unsigned char ref_hash[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    if (!framecheck_test_setup(test, frame_hash)) {
        return;
    }
    CHECK(test, framecheck_kit_store_bytes(framecheck_test_rgb, sizeof framecheck_test_rgb, ref_hash));
    framecheck_kit_fill_wanted(&wanted, 103u, frame_hash, ref_hash);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = FRAMECHECK_KIND_CROP;
    framecheck_test_push(test, &wanted);
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 103u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_MATCH);
    CHECK_EQ_U64(test, done.differing, 0u);
    CHECK_EQ_MEM(test, done.digest, sizeof done.digest, framecheck_test_zero_hash,
                 sizeof framecheck_test_zero_hash);
}

static void t_framecheck_crop_no_match_counts_differing(ctest_t *test) {
    unsigned char frame_hash[FRAMECHECK_HASH_BYTES];
    unsigned char ref_hash[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    if (!framecheck_test_setup(test, frame_hash)) {
        return;
    }
    CHECK(test, framecheck_kit_store_bytes(framecheck_test_other_rgb, sizeof framecheck_test_other_rgb,
                                           ref_hash));
    framecheck_kit_fill_wanted(&wanted, 104u, frame_hash, ref_hash);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = FRAMECHECK_KIND_CROP;
    framecheck_test_push(test, &wanted);
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 104u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_NO_MATCH);
    CHECK_EQ_U64(test, done.differing, 1u);
    CHECK_EQ_MEM(test, done.digest, sizeof done.digest, framecheck_test_zero_hash,
                 sizeof framecheck_test_zero_hash);
}

static void t_framecheck_frame_missing_is_answered(ctest_t *test) {
    framecheck_wanted wanted;
    framecheck_kit_reset();
    CHECK(test, framecheck_kit_start());
    framecheck_kit_fill_wanted(&wanted, 105u, framecheck_test_zero_hash, framecheck_test_zero_hash);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = FRAMECHECK_KIND_HASH;
    framecheck_test_push(test, &wanted);
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 105u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_FRAME_MISSING);
    CHECK_EQ_U64(test, done.differing, 0u);
}

static void t_framecheck_reference_missing_is_answered(ctest_t *test) {
    unsigned char frame_hash[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    if (!framecheck_test_setup(test, frame_hash)) {
        return;
    }
    framecheck_kit_fill_wanted(&wanted, 106u, frame_hash, framecheck_test_zero_hash);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = FRAMECHECK_KIND_CROP;
    framecheck_test_push(test, &wanted);
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 106u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_REF_MISSING);
}

static void t_framecheck_not_png_is_frame_bad(ctest_t *test) {
    const uint8_t not_png[5] = {1u, 2u, 3u, 4u, 5u};
    unsigned char frame_hash[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    framecheck_kit_reset();
    CHECK(test, framecheck_kit_start());
    CHECK(test, framecheck_kit_store_bytes(not_png, sizeof not_png, frame_hash));
    framecheck_kit_fill_wanted(&wanted, 107u, frame_hash, framecheck_test_zero_hash);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = FRAMECHECK_KIND_HASH;
    framecheck_test_push(test, &wanted);
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 107u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_FRAME_BAD);
}

static void t_framecheck_reference_wrong_length_is_ref_bad(ctest_t *test) {
    const uint8_t short_reference[2] = {0x12u, 0x34u};
    unsigned char frame_hash[FRAMECHECK_HASH_BYTES];
    unsigned char ref_hash[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    if (!framecheck_test_setup(test, frame_hash)) {
        return;
    }
    CHECK(test, framecheck_kit_store_bytes(short_reference, sizeof short_reference, ref_hash));
    framecheck_kit_fill_wanted(&wanted, 108u, frame_hash, ref_hash);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = FRAMECHECK_KIND_CROP;
    framecheck_test_push(test, &wanted);
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 108u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_REF_BAD);
}

static void t_framecheck_rectangle_outside_frame_is_frame_bad(ctest_t *test) {
    unsigned char frame_hash[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    if (!framecheck_test_setup(test, frame_hash)) {
        return;
    }
    framecheck_kit_fill_wanted(&wanted, 109u, frame_hash, framecheck_test_zero_hash);
    framecheck_test_rect_1x1(&wanted);
    wanted.left = 1u;
    wanted.kind = FRAMECHECK_KIND_HASH;
    framecheck_test_push(test, &wanted);
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 109u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_FRAME_BAD);
}

static void t_framecheck_bad_kind_is_request_bad(ctest_t *test) {
    framecheck_wanted wanted;
    framecheck_kit_reset();
    CHECK(test, framecheck_kit_start());
    framecheck_kit_fill_wanted(&wanted, 110u, framecheck_test_zero_hash, framecheck_test_zero_hash);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = 3u;
    framecheck_test_raw(test, &wanted, false);
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 110u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_REQUEST_BAD);
}

static void t_framecheck_bad_tolerance_is_request_bad(ctest_t *test) {
    framecheck_wanted wanted;
    framecheck_kit_reset();
    CHECK(test, framecheck_kit_start());
    framecheck_kit_fill_wanted(&wanted, 111u, framecheck_test_zero_hash, framecheck_test_zero_hash);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = FRAMECHECK_KIND_CROP;
    wanted.tol_pct = 101u;
    framecheck_test_raw(test, &wanted, false);
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 111u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_REQUEST_BAD);
}

static void t_framecheck_nonzero_reserved_is_request_bad(ctest_t *test) {
    framecheck_wanted first;
    framecheck_wanted last;
    framecheck_kit_reset();
    CHECK(test, framecheck_kit_start());
    framecheck_kit_fill_wanted(&first, 112u, framecheck_test_zero_hash, framecheck_test_zero_hash);
    framecheck_test_rect_1x1(&first);
    first.kind = FRAMECHECK_KIND_HASH;
    first.reserved[0] = 1u;
    framecheck_test_raw(test, &first, false);
    framecheck_kit_fill_wanted(&last, 113u, framecheck_test_zero_hash, framecheck_test_zero_hash);
    framecheck_test_rect_1x1(&last);
    last.kind = FRAMECHECK_KIND_HASH;
    last.reserved[4] = 1u;
    framecheck_test_raw(test, &last, false);
    framecheck_done done_first = framecheck_test_done(test, 0u);
    framecheck_done done_last = framecheck_test_done(test, 1u);
    CHECK_EQ_U64(test, done_first.request_num, 112u);
    CHECK_EQ_U64(test, done_first.outcome, FRAMECHECK_REQUEST_BAD);
    CHECK_EQ_U64(test, done_last.request_num, 113u);
    CHECK_EQ_U64(test, done_last.outcome, FRAMECHECK_REQUEST_BAD);
}

static void t_framecheck_short_request_is_request_bad(ctest_t *test) {
    framecheck_wanted wanted;
    framecheck_kit_reset();
    CHECK(test, framecheck_kit_start());
    framecheck_kit_fill_wanted(&wanted, 114u, framecheck_test_zero_hash, framecheck_test_zero_hash);
    CHECK(test, framecheck_kit_deliver_raw(KIT_OUT_WANTED, &wanted, 8u, false));
    CHECK(test, framecheck_kit_run());
    framecheck_done done = framecheck_test_done(test, 0u);
    CHECK_EQ_U64(test, done.request_num, 114u);
    CHECK_EQ_U64(test, done.outcome, FRAMECHECK_REQUEST_BAD);
}

static void t_framecheck_two_requests_answered_in_order(ctest_t *test) {
    unsigned char frame_hash[FRAMECHECK_HASH_BYTES];
    unsigned char expected[FRAMECHECK_HASH_BYTES];
    unsigned char other[FRAMECHECK_HASH_BYTES];
    framecheck_wanted first;
    framecheck_wanted second;
    if (!framecheck_test_setup(test, frame_hash)) {
        return;
    }
    CHECK(test, sha256_of(framecheck_test_rgb, sizeof framecheck_test_rgb, expected));
    CHECK(test, sha256_of(framecheck_test_other_rgb, sizeof framecheck_test_other_rgb, other));
    framecheck_kit_fill_wanted(&first, 201u, frame_hash, expected);
    framecheck_test_rect_1x1(&first);
    first.kind = FRAMECHECK_KIND_HASH;
    framecheck_kit_fill_wanted(&second, 202u, frame_hash, other);
    framecheck_test_rect_1x1(&second);
    second.kind = FRAMECHECK_KIND_HASH;
    CHECK(test, framecheck_kit_push_wanted(&first));
    CHECK(test, framecheck_kit_push_wanted(&second));
    CHECK(test, framecheck_kit_run());
    CHECK_EQ_U64(test, framecheck_kit_state()->count, 2u);
    framecheck_done done_first = framecheck_test_done(test, 0u);
    framecheck_done done_second = framecheck_test_done(test, 1u);
    CHECK_EQ_U64(test, done_first.request_num, 201u);
    CHECK_EQ_U64(test, done_first.outcome, FRAMECHECK_MATCH);
    CHECK_EQ_U64(test, done_second.request_num, 202u);
    CHECK_EQ_U64(test, done_second.outcome, FRAMECHECK_NO_MATCH);
}

static void t_framecheck_replayed_delivery_answered_once(ctest_t *test) {
    unsigned char frame_hash[FRAMECHECK_HASH_BYTES];
    unsigned char expected[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    if (!framecheck_test_setup(test, frame_hash)) {
        return;
    }
    CHECK(test, sha256_of(framecheck_test_rgb, sizeof framecheck_test_rgb, expected));
    framecheck_kit_fill_wanted(&wanted, 115u, frame_hash, expected);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = FRAMECHECK_KIND_HASH;
    framecheck_test_raw(test, &wanted, false);
    CHECK_EQ_U64(test, framecheck_kit_state()->count, 1u);
    framecheck_test_raw(test, &wanted, true);
    CHECK_EQ_U64(test, framecheck_kit_state()->count, 1u);
    CHECK_EQ_U64(test, framecheck_kit_state()->total, 1u);
}

static void t_framecheck_pending_ring_bounds(ctest_t *test) {
    framecheck_done filler;
    framecheck_wanted wanted;
    framecheck_kit_reset();
    CHECK(test, framecheck_kit_start());
    memset(&filler, 0, sizeof filler);
    filler.outcome = FRAMECHECK_MATCH;
    uint32_t accepted = 0u;
    for (uint32_t index = 0u; index < 32u; index++) {
        evhost_input input = {KIT_SYSTEM, KIT_IN_DONE, (uint32_t)sizeof filler, &filler};
        if (evhost_push(&framecheck_kit.host, &input) == EVHOST_OK) {
            accepted++;
        }
    }
    CHECK_EQ_U64(test, accepted, 32u);
    framecheck_kit_fill_wanted(&wanted, 116u, framecheck_test_zero_hash, framecheck_test_zero_hash);
    framecheck_test_rect_1x1(&wanted);
    wanted.kind = FRAMECHECK_KIND_HASH;
    for (uint32_t index = 0u; index < 18u; index++) {
        CHECK(test, framecheck_kit_deliver_raw(KIT_OUT_WANTED, &wanted, (uint32_t)sizeof wanted, false));
    }
    CHECK_EQ_U64(test, framecheck_dropped_answers(&framecheck_kit.driver), 1u);
}

static void t_framecheck_memory_size_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(framecheck), 1116624u);
    CHECK_EQ_U64(test, sizeof(pngrows_work_t), 1115368u);
    CHECK_EQ_U64(test, sizeof(pixcheck_run), 224u);
    CHECK_EQ_U64(test, sizeof(framecheck_pending), 56u);
    CHECK_EQ_U64(test, FRAMECHECK_PENDING_MAX, 16u);
}

static const framecheck_blob_ops test_blob_ops = {blobs_window};

static void framecheck_test_base_config(framecheck_config *config) {
    memset(config, 0, sizeof *config);
    config->host = &framecheck_kit.host;
    config->blob = &test_blob_ops;
    config->kinds.system = KIT_SYSTEM;
    config->kinds.wanted_kind = KIT_OUT_WANTED;
    config->kinds.done_kind = KIT_IN_DONE;
}

static void t_framecheck_init_refuses_null_config(ctest_t *test) {
    framecheck_config config;
    CHECK(test, !framecheck_init(NULL, NULL));
    CHECK(test, !framecheck_init(&framecheck_test_init_driver, NULL));
    memset(&config, 0, sizeof config);
    CHECK(test, !framecheck_init(&framecheck_test_init_driver, &config));
    config.host = &framecheck_kit.host;
    CHECK(test, !framecheck_init(&framecheck_test_init_driver, &config));
}

static void t_framecheck_init_refuses_bad_kinds(ctest_t *test) {
    framecheck_config config;
    framecheck_test_base_config(&config);
    config.kinds.system = EV_MAX_SYSTEMS;
    CHECK(test, !framecheck_init(&framecheck_test_init_driver, &config));
    framecheck_test_base_config(&config);
    config.kinds.wanted_kind = EV_SCOPE_KINDS - 1u;
    CHECK(test, !framecheck_init(&framecheck_test_init_driver, &config));
    framecheck_test_base_config(&config);
    config.kinds.done_kind = EV_SCOPE_KINDS - 1u;
    CHECK(test, !framecheck_init(&framecheck_test_init_driver, &config));
    framecheck_test_base_config(&config);
    config.kinds.done_kind = config.kinds.wanted_kind;
    CHECK(test, !framecheck_init(&framecheck_test_init_driver, &config));
}

static void t_framecheck_init_accepts_good_config(ctest_t *test) {
    framecheck_config config;
    framecheck_test_base_config(&config);
    CHECK(test, framecheck_init(&framecheck_test_init_driver, &config));
    drv port = framecheck_driver(&framecheck_test_init_driver);
    CHECK(test, port.self == &framecheck_test_init_driver);
    CHECK(test, port.ops != NULL && port.ops->take != NULL && port.ops->idle_ms != NULL &&
          port.ops->turn != NULL && port.ops->busy != NULL);
    CHECK_EQ_U64(test, framecheck_dropped_answers(NULL), 0u);
}

CTEST_SUITE("framecheck_driver",
            {"framecheck_hash_match_returns_digest", t_framecheck_hash_match_returns_digest},
            {"framecheck_hash_no_match_still_returns_digest", t_framecheck_hash_no_match_still_returns_digest},
            {"framecheck_crop_match_reports_no_differing", t_framecheck_crop_match_reports_no_differing},
            {"framecheck_crop_no_match_counts_differing", t_framecheck_crop_no_match_counts_differing},
            {"framecheck_frame_missing_is_answered", t_framecheck_frame_missing_is_answered},
            {"framecheck_reference_missing_is_answered", t_framecheck_reference_missing_is_answered},
            {"framecheck_not_png_is_frame_bad", t_framecheck_not_png_is_frame_bad},
            {"framecheck_reference_wrong_length_is_ref_bad", t_framecheck_reference_wrong_length_is_ref_bad},
            {"framecheck_rectangle_outside_frame_is_frame_bad",
             t_framecheck_rectangle_outside_frame_is_frame_bad},
            {"framecheck_bad_kind_is_request_bad", t_framecheck_bad_kind_is_request_bad},
            {"framecheck_bad_tolerance_is_request_bad", t_framecheck_bad_tolerance_is_request_bad},
            {"framecheck_nonzero_reserved_is_request_bad", t_framecheck_nonzero_reserved_is_request_bad},
            {"framecheck_short_request_is_request_bad", t_framecheck_short_request_is_request_bad},
            {"framecheck_two_requests_answered_in_order", t_framecheck_two_requests_answered_in_order},
            {"framecheck_replayed_delivery_answered_once", t_framecheck_replayed_delivery_answered_once},
            {"framecheck_pending_ring_bounds", t_framecheck_pending_ring_bounds},
            {"framecheck_memory_size_pinned", t_framecheck_memory_size_pinned},
            {"framecheck_init_refuses_null_config", t_framecheck_init_refuses_null_config},
            {"framecheck_init_refuses_bad_kinds", t_framecheck_init_refuses_bad_kinds},
            {"framecheck_init_accepts_good_config", t_framecheck_init_accepts_good_config})
