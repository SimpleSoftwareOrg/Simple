#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

enum { RELEASE_CHANNEL = 1, RELEASE_AT_S = 700 };

static void release_id(uint8_t tag, uint32_t num, uint8_t out[EDITORIAL_ID_BYTES]) {
    pub_follow_bench_id(out, tag, num);
}

static void release_seed_edit(uint32_t num) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    release_id(0x30u, num, pub_id);
    release_id(0x10u, num, post_id);
    release_id(0x20u, num, event_id);
    pub_follow_bench_seed_post(post_id, event_id, 2u, EDITORIAL_POST_APPROVED_STATE);
    pub_follow_bench_seed_pub(pub_id, post_id, "42");
}

static void release_open(ctest_t *test, uint32_t edits) {
    CHECK(test, pub_follow_bench_open());
    pub_follow_bench_set_channel(RELEASE_CHANNEL, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    for (uint32_t num = 1u; num <= edits; num++) release_seed_edit(num);
}

static uint32_t release_count(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < pub_follow_bench_outputs(); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (pub_follow_bench_output(index, &head, &payload) && head.kind == kind) count += 1u;
    }
    return count;
}

static void release_batch(ctest_t *test) {
    editorial_week_batch_released released = {.week_day = 20612, .total = 1, .channel = RELEASE_CHANNEL};
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_WEEK_BATCH_RELEASED, &released, sizeof released), EVTEST_OK);
}

static void release_tick(ctest_t *test) {
    clock_tick tick = {.at_s = RELEASE_AT_S};
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_CLOCK_TICK, &tick, sizeof tick), EVTEST_OK);
}

static void release_expect_wake(ctest_t *test, uint32_t from_s) {
    for (uint32_t index = 0; index < pub_follow_bench_outputs(); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        clock_wake wake;
        if (!pub_follow_bench_output(index, &head, &payload) || head.kind != EDITORIAL_CLOCK_WAKE) continue;
        CHECK_EQ_U64(test, head.len, sizeof wake);
        memcpy(&wake, payload, sizeof wake);
        CHECK_EQ_U64(test, wake.after_s, 1u);
        CHECK_EQ_U64(test, wake.from_s, from_s);
    }
    CHECK_EQ_U64(test, release_count(EDITORIAL_CLOCK_WAKE), 1u);
}

static void t_release_only_asks_for_a_tick(ctest_t *test) {
    release_open(test, 1u);
    release_batch(test);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
    release_expect_wake(test, 0u);
    CHECK_EQ_U64(test, pub_follow_bench_follow()->action_count, 0u);
}

static void t_release_the_tick_sends_the_edit_once(ctest_t *test) {
    release_open(test, 1u);
    release_batch(test);
    release_tick(test);
    CHECK_EQ_U64(test, release_count(EDITORIAL_PUB_FOLLOW_OP), 1u);
    CHECK_EQ_U64(test, release_count(EDITORIAL_CLOCK_WAKE), 0u);
    release_tick(test);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

static void t_release_every_waiting_edit_gets_its_tick(ctest_t *test) {
    release_open(test, 3u);
    release_batch(test);
    for (uint32_t left = 3u; left > 0u; left--) {
        release_tick(test);
        CHECK_EQ_U64(test, release_count(EDITORIAL_PUB_FOLLOW_OP), 1u);
        if (left > 1u) release_expect_wake(test, RELEASE_AT_S);
        if (left == 1u) CHECK_EQ_U64(test, release_count(EDITORIAL_CLOCK_WAKE), 0u);
    }
    release_tick(test);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

static void t_release_a_full_book_asks_for_no_more_ticks(ctest_t *test) {
    release_open(test, 2u);
    pub_follow_bench_follow()->action_count = PUB_FOLLOW_ACTION_CAP;
    release_tick(test);
    CHECK_EQ_U64(test, release_count(EDITORIAL_CLOCK_WAKE), 0u);
}

static void t_release_a_post_withdrawn_before_the_tick_is_left_alone(ctest_t *test) {
    release_open(test, 1u);
    release_batch(test);
    pub_follow_bench_posts()->entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    release_tick(test);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

static void t_release_a_message_gone_before_the_tick_is_not_edited(ctest_t *test) {
    editorial_pub_follow_closed closed = {.channel = RELEASE_CHANNEL, .reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN};
    release_id(0x30u, 1u, closed.pub_id);
    release_id(0x10u, 1u, closed.post_id);
    release_open(test, 1u);
    release_batch(test);
    CHECK_EQ_I64(test, pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed), EVTEST_OK);
    release_tick(test);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

static void t_release_a_text_changed_before_the_tick_waits_for_its_approval(ctest_t *test) {
    release_open(test, 1u);
    release_batch(test);
    pub_follow_bench_posts()->entries[0].revision = 3u;
    pub_follow_bench_posts()->entries[0].state = EDITORIAL_POST_DRAFT;
    release_tick(test);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

CTEST_SUITE("pub_follow_release",
            {"only_asks_for_a_tick", t_release_only_asks_for_a_tick},
            {"the_tick_sends_the_edit_once", t_release_the_tick_sends_the_edit_once},
            {"every_waiting_edit_gets_its_tick", t_release_every_waiting_edit_gets_its_tick},
            {"a_full_book_asks_for_no_more_ticks", t_release_a_full_book_asks_for_no_more_ticks},
            {"a_post_withdrawn_before_the_tick_is_left_alone", t_release_a_post_withdrawn_before_the_tick_is_left_alone},
            {"a_message_gone_before_the_tick_is_not_edited", t_release_a_message_gone_before_the_tick_is_not_edited},
            {"a_text_changed_before_the_tick_waits_for_its_approval",
             t_release_a_text_changed_before_the_tick_waits_for_its_approval})
