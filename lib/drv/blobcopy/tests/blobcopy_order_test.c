#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobcopy/tests/blobcopy_kit.h"

static unsigned char order_digests[7][LISTFRAME_DIGEST_BYTES];

static void setup_large_and_small(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_record *first;
    blobcopy_kit_record *third;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){3000000u, 5u}, order_digests[0]));
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 1u}, order_digests[1]));
    first = blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, order_digests[0], 3000000u, IO_STORED_OK);
    CHECK_EQ_U64(test, blobcopy_kit_feed(BLOBCOPY_KIT_COPY, first), BLOBCOPY_OK);
    CHECK_EQ_U64(test, blobcopy_kit_feed(BLOBCOPY_KIT_COPY, blobcopy_kit_add_plain(BLOBCOPY_KIT_LIST_ONE)), BLOBCOPY_OK);
    third = blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, order_digests[1], 5000u, IO_STORED_OK);
    CHECK_EQ_U64(test, blobcopy_kit_feed(BLOBCOPY_KIT_COPY, third), BLOBCOPY_OK);
    blobcopy_passed(copy, BLOBCOPY_KIT_LIST_ONE, 448u);
    blobcopy_look_over(copy, BLOBCOPY_KIT_LIST_ONE);
    CHECK_EQ_U64(test, copy->lists[0].passed, 448u);
}

static void t_a_large_file_does_not_hold_back_later_events_that_need_none(ctest_t *test) {
    setup_large_and_small(test);
    blobcopy_kit_rounds(2u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 1u}, order_digests[1]));
    CHECK(test, !blobcopy_kit_has(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, order_digests[0]));
    blobcopy_kit_rounds(755u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){3000000u, 5u}, order_digests[0]));
}

static void t_it_does_hold_back_those_that_come_after_it_and_need_one(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    setup_large_and_small(test);
    blobcopy_kit_rounds(2u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
    blobcopy_kit_rounds(754u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
    blobcopy_kit_round();
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 448u);
}

static void t_a_file_that_can_be_made_again_is_not_sent(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].made_again_blob = true;
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 1u}, order_digests[0]));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, order_digests[0], 5000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_rounds(5u);
    CHECK_EQ_U64(test, blobcopy_kit_world.frames_sent, 0u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 192u);
}

static void make_five_large(ctest_t *test) {
    blobcopy_kit_reset();
    for (uint32_t index = 0; index < 7u; index++) {
        CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, index + 1u}, order_digests[index]));
    }
    for (uint32_t index = 0; index < 5u; index++) {
        (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, order_digests[index], 2000000u, IO_STORED_OK);
    }
}

static void t_small_files_come_first_and_one_way_stays_free(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    make_five_large(test);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    (void)blobcopy_turn(copy, blobcopy_kit_world.now_ms, 64u);
    CHECK_EQ_U64(test, blobcopy_kit_world.ask_count, 3u);
    CHECK(test, memcmp(blobcopy_kit_world.asks[0].digest, order_digests[0], LISTFRAME_DIGEST_BYTES) == 0);
    CHECK(test, memcmp(blobcopy_kit_world.asks[1].digest, order_digests[1], LISTFRAME_DIGEST_BYTES) == 0);
    CHECK(test, memcmp(blobcopy_kit_world.asks[2].digest, order_digests[2], LISTFRAME_DIGEST_BYTES) == 0);
    make_five_large(test);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, order_digests[5], 100u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    (void)blobcopy_turn(copy, blobcopy_kit_world.now_ms, 64u);
    CHECK_EQ_U64(test, blobcopy_kit_world.ask_count, 4u);
    CHECK(test, memcmp(blobcopy_kit_world.asks[0].digest, order_digests[5], LISTFRAME_DIGEST_BYTES) == 0);
    make_five_large(test);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, order_digests[5], 100u, IO_STORED_OK);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, order_digests[6], 100u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    (void)blobcopy_turn(copy, blobcopy_kit_world.now_ms, 64u);
    CHECK_EQ_U64(test, blobcopy_kit_world.ask_count, 4u);
    CHECK(test, memcmp(blobcopy_kit_world.asks[0].digest, order_digests[5], LISTFRAME_DIGEST_BYTES) == 0);
    CHECK(test, memcmp(blobcopy_kit_world.asks[1].digest, order_digests[6], LISTFRAME_DIGEST_BYTES) == 0);
}

static void t_events_go_before_files(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy *lead = &blobcopy_kit_world.sides[BLOBCOPY_KIT_LEAD].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 1u}, order_digests[0]));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, order_digests[0], 5000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    for (uint32_t index = 0; index < 10u; index++) {
        CHECK_EQ_U64(test, blobcopy_turn(copy, blobcopy_kit_world.now_ms, 0u), 0u);
        CHECK_EQ_U64(test, blobcopy_turn(lead, blobcopy_kit_world.now_ms, 0u), 0u);
    }
    CHECK_EQ_U64(test, blobcopy_kit_world.frames_sent, 0u);
    CHECK_EQ_U64(test, blobcopy_turn(copy, blobcopy_kit_world.now_ms, 1u), 1u);
    CHECK_EQ_U64(test, blobcopy_kit_world.frames_sent, 1u);
}

static void t_two_events_for_one_file(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 1u}, order_digests[0]));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, order_digests[0], 5000u, IO_STORED_OK);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, order_digests[0], 5000u, IO_STORED_OK);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_TWO, order_digests[0], 5000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_rounds(3u);
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, 2u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 320u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_TWO), 448u);
}

CTEST_SUITE("blobcopy_order",
            {"a_large_file_does_not_hold_back_later_events_that_need_none", t_a_large_file_does_not_hold_back_later_events_that_need_none},
            {"it_does_hold_back_those_that_come_after_it_and_need_one", t_it_does_hold_back_those_that_come_after_it_and_need_one},
            {"a_file_that_can_be_made_again_is_not_sent", t_a_file_that_can_be_made_again_is_not_sent},
            {"small_files_come_first_and_one_way_stays_free", t_small_files_come_first_and_one_way_stays_free},
            {"events_go_before_files", t_events_go_before_files},
            {"two_events_for_one_file", t_two_events_for_one_file})
