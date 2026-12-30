#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

static uint32_t offer_dues;
static uint32_t offer_wakes;
static uint32_t offer_fails;

static uint32_t offer_outputs(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&publications_bench_kit()->bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&publications_bench_kit()->bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

static bool offer_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = 1797000000000000, .stored = true};
    if (evtest_kit_deliver(publications_bench_kit(), &event) != EVTEST_OK) return false;
    offer_dues = offer_outputs(EDITORIAL_PUB_DUE);
    offer_wakes = offer_outputs(EDITORIAL_CLOCK_WAKE);
    offer_fails = offer_outputs(EDITORIAL_PUB_FAILED);
    if (evtest_kit_fold_outputs(publications_bench_kit()) != EVTEST_OK) return false;
    return bench_fold_event(kind, payload, len);
}

static bool offer_tick(uint32_t at_s) {
    clock_tick tick = {.at_s = at_s};
    return offer_step(EDITORIAL_CLOCK_TICK, &tick, sizeof tick);
}

static bool offer_room(uint8_t channel) {
    channels_ended ended = {.operation = CHANNELS_OP_SEND, .channel = channel, .result = CHANNELS_RESULT_QUEUE_BUSY};
    return offer_step(CHANNELS_ENDED, &ended, sizeof ended);
}

static bool offer_started(uint32_t num, uint8_t channel) {
    editorial_pub_due due = bench_make_due(num, 1u, channel, EDITORIAL_MODE_API);
    channels_started started = {.call = num, .operation = CHANNELS_OP_SEND, .attempt = 1u, .channel = channel,
                                .service = 1u, .step = CHANNELS_STEP_SINGLE};
    memcpy(started.pub_id, due.pub_id, sizeof started.pub_id);
    return bench_fold_event(CHANNELS_STARTED, &started, sizeof started);
}

static void offer_seed(ctest_t *test, uint32_t first, uint32_t count, uint8_t channel) {
    for (uint32_t num = first; num < first + count; num++) {
        editorial_pub_due due = bench_make_due(num, 1u, channel, EDITORIAL_MODE_API);
        CHECK(test, bench_fold_due(&due));
    }
}

static void t_offer_room_brings_every_waiting_post_again(ctest_t *test) {
    CHECK(test, publications_bench_open());
    offer_seed(test, 1u, 20u, 3u);
    CHECK(test, offer_room(3u));
    CHECK_EQ_U64(test, offer_wakes, 1u);
    CHECK(test, offer_tick(1u));
    CHECK_EQ_U64(test, offer_dues, 16u);
    CHECK_EQ_U64(test, offer_wakes, 1u);
    CHECK(test, offer_tick(2u));
    CHECK_EQ_U64(test, offer_dues, 4u);
    CHECK(test, offer_tick(3u));
    CHECK_EQ_U64(test, offer_dues, 0u);
    CHECK_EQ_U64(test, publications_bench_book()->offers, 0u);
    CHECK_EQ_U64(test, publications_bench_book()->n_ignored, 0u);
    CHECK_EQ_U64(test, publications_count(publications_bench_book()), 20u);
}

static void t_offer_leaves_other_channels_and_taken_posts_alone(ctest_t *test) {
    CHECK(test, publications_bench_open());
    offer_seed(test, 1u, 3u, 3u);
    offer_seed(test, 11u, 3u, 4u);
    CHECK(test, offer_started(2u, 3u));
    CHECK(test, offer_room(3u));
    CHECK(test, offer_tick(1u));
    CHECK_EQ_U64(test, offer_dues, 2u);
}

static void t_offer_a_started_post_is_never_offered_when_many_wait(ctest_t *test) {
    CHECK(test, publications_bench_open());
    offer_seed(test, 1u, 40u, 3u);
    for (uint32_t num = 1; num <= 40u; num++) CHECK(test, offer_started(num, 3u));
    CHECK_EQ_U64(test, publications_bench_book()->pending_count, 40u);
    CHECK(test, offer_room(3u));
    CHECK(test, offer_tick(1u));
    CHECK_EQ_U64(test, offer_dues, 0u);
}

static void t_offer_a_manual_post_is_never_offered(ctest_t *test) {
    editorial_pub_due due = bench_make_due(1u, 1u, 3u, EDITORIAL_MODE_MANUAL);
    CHECK(test, publications_bench_open());
    CHECK(test, bench_fold_due(&due));
    CHECK(test, offer_room(3u));
    CHECK(test, offer_tick(1u));
    CHECK_EQ_U64(test, offer_dues, 0u);
}

static bool offer_refused(uint32_t num) {
    editorial_pub_due due = bench_make_due(num, 1u, 3u, EDITORIAL_MODE_API);
    channels_ended ended = {.operation = CHANNELS_OP_SEND, .channel = 3u, .result = CHANNELS_RESULT_CONTENT_REFUSED};
    memcpy(ended.pub_id, due.pub_id, sizeof ended.pub_id);
    return bench_fold_event(CHANNELS_ENDED, &ended, sizeof ended);
}

static void t_offer_a_refusal_without_a_call_fails_the_post(ctest_t *test) {
    editorial_pub_due due = bench_make_due(1u, 1u, 3u, EDITORIAL_MODE_API);
    CHECK(test, publications_bench_open());
    offer_seed(test, 1u, 1u, 3u);
    CHECK(test, offer_refused(1u));
    CHECK(test, offer_room(3u));
    CHECK(test, offer_tick(1u));
    CHECK_EQ_U64(test, offer_dues, 0u);
    CHECK_EQ_U64(test, offer_fails, 1u);
    CHECK_EQ_U64(test, publications_by_id(publications_bench_book(), due.pub_id)->state, EDITORIAL_PUB_FAILED_STATE);
}

static void t_offer_every_refusal_finds_a_place(ctest_t *test) {
    CHECK(test, publications_bench_open());
    offer_seed(test, 1u, 33u, 3u);
    for (uint32_t num = 1; num <= 33u; num++) CHECK(test, offer_refused(num));
    CHECK_EQ_U64(test, publications_bench_book()->pending_count, 33u);
    for (uint32_t second = 1; second <= 33u; second++) {
        CHECK(test, offer_tick(second));
        CHECK_EQ_U64(test, offer_dues, 0u);
        CHECK_EQ_U64(test, offer_fails, 1u);
    }
    CHECK_EQ_U64(test, publications_bench_book()->pending_count, 0u);
}

CTEST_SUITE("publications_offer",
            {"room_brings_every_waiting_post_again", t_offer_room_brings_every_waiting_post_again},
            {"leaves_other_channels_and_taken_posts_alone", t_offer_leaves_other_channels_and_taken_posts_alone},
            {"a_started_post_is_never_offered_when_many_wait", t_offer_a_started_post_is_never_offered_when_many_wait},
            {"a_manual_post_is_never_offered", t_offer_a_manual_post_is_never_offered},
            {"a_refusal_without_a_call_fails_the_post", t_offer_a_refusal_without_a_call_fails_the_post},
            {"every_refusal_finds_a_place", t_offer_every_refusal_finds_a_place})
