#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

enum { BURST_ENDS = 64, BURST_CHANNEL = 3, BURST_JOBS = 70,
       BURST_JOB_OPENED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS, BURST_JOB_CLAIMED = BURST_JOB_OPENED + 1 };

static bool burst_tick(uint32_t at_s) {
    clock_tick tick = {.at_s = at_s};
    evtest_event event = {.kind = EDITORIAL_CLOCK_TICK, .len = sizeof tick, .payload = &tick,
                          .time_us = 1797000000000000, .stored = true};
    if (evtest_kit_deliver(publications_bench_kit(), &event) != EVTEST_OK) return false;
    return evtest_kit_fold_outputs(publications_bench_kit()) == EVTEST_OK && bench_fold_event(event.kind, event.payload, event.len);
}

static bool burst_drain(void) {
    for (uint32_t second = 1; second <= 4u * BURST_ENDS && publications_bench_book()->pending_count > 0; second++) {
        if (!burst_tick(second)) return false;
    }
    return publications_bench_book()->pending_count == 0;
}

static const publications_record *burst_record(uint32_t num, uint8_t mode) {
    editorial_pub_due due = bench_make_due(num, 1u, BURST_CHANNEL, mode);
    return publications_by_id(publications_bench_book(), due.pub_id);
}

static bool burst_started(uint32_t num) {
    editorial_pub_due due = bench_make_due(num, 1u, BURST_CHANNEL, EDITORIAL_MODE_API);
    channels_started started = {.call = num, .operation = CHANNELS_OP_SEND, .attempt = 1u, .channel = BURST_CHANNEL,
                                .service = 1u, .step = CHANNELS_STEP_SINGLE};
    memcpy(started.pub_id, due.pub_id, sizeof started.pub_id);
    return bench_fold_due(&due) && bench_fold_event(CHANNELS_STARTED, &started, sizeof started);
}

static bool burst_ended(uint32_t num, uint8_t result) {
    editorial_pub_due due = bench_make_due(num, 1u, BURST_CHANNEL, EDITORIAL_MODE_API);
    unsigned char bytes[CHANNELS_ENDED_BYTES + 2u] = {0};
    channels_ended ended = {.call = num, .operation = CHANNELS_OP_SEND, .channel = BURST_CHANNEL, .result = result};
    uint32_t tail = result == CHANNELS_RESULT_LIVE ? 2u : 0u;
    ended.remote_id_bytes = tail == 0u ? 0u : 2u;
    memcpy(ended.pub_id, due.pub_id, sizeof ended.pub_id);
    memcpy(bytes, &ended, CHANNELS_ENDED_BYTES);
    bytes[CHANNELS_ENDED_BYTES] = (unsigned char)('0' + num / 10u);
    bytes[CHANNELS_ENDED_BYTES + 1u] = (unsigned char)('0' + num % 10u);
    return bench_fold_event(CHANNELS_ENDED, bytes, CHANNELS_ENDED_BYTES + tail);
}

static uint8_t burst_result(uint32_t num) {
    if (num % 3u == 0u) return CHANNELS_RESULT_CONTENT_REFUSED;
    return num % 3u == 1u ? CHANNELS_RESULT_LIVE : CHANNELS_RESULT_UNKNOWN;
}

static uint8_t burst_state(uint32_t num) {
    if (num % 3u == 0u) return EDITORIAL_PUB_FAILED_STATE;
    return num % 3u == 1u ? EDITORIAL_PUB_LIVE_STATE : EDITORIAL_PUB_UNKNOWN_STATE;
}

static void t_burst_sixty_four_ends_in_one_step_are_all_kept(ctest_t *test) {
    CHECK(test, publications_bench_open());
    for (uint32_t num = 1; num <= BURST_ENDS; num++) CHECK(test, burst_started(num));
    for (uint32_t num = 1; num <= BURST_ENDS; num++) CHECK(test, burst_ended(num, burst_result(num)));
    CHECK_EQ_U64(test, publications_bench_book()->pending_count, 2u * BURST_ENDS);
    CHECK(test, burst_drain());
    for (uint32_t num = 1; num <= BURST_ENDS; num++) {
        CHECK_EQ_U64(test, burst_record(num, EDITORIAL_MODE_API)->state, burst_state(num));
    }
    CHECK_EQ_U64(test, publications_bench_book()->n_ignored, 0u);
}

static void t_burst_every_live_post_keeps_its_own_id(ctest_t *test) {
    CHECK(test, publications_bench_open());
    for (uint32_t num = 1; num <= BURST_ENDS; num++) CHECK(test, burst_started(num));
    for (uint32_t num = 1; num <= BURST_ENDS; num++) CHECK(test, burst_ended(num, CHANNELS_RESULT_LIVE));
    CHECK(test, burst_drain());
    for (uint32_t num = 1; num <= BURST_ENDS; num++) {
        const publications_record *rec = burst_record(num, EDITORIAL_MODE_API);
        const char *remote = publications_bench_book()->remote_ids[rec - publications_bench_book()->records];
        CHECK_EQ_U64(test, rec->state, EDITORIAL_PUB_LIVE_STATE);
        CHECK_EQ_U64(test, (uint64_t)(remote[0] - '0') * 10u + (uint64_t)(remote[1] - '0'), num);
    }
}

static void t_burst_the_list_has_a_place_for_every_kind_of_every_post(ctest_t *test) {
    CHECK_EQ_U64(test, PUBLICATIONS_PENDING_CAP, (uint64_t)PUBLICATIONS_CAP * PUBLICATIONS_PENDING_KINDS);
    CHECK(test, publications_bench_open());
    CHECK(test, burst_started(1u));
    CHECK(test, burst_started(1u));
    for (uint32_t again = 0; again < 40u; again++) CHECK(test, burst_ended(1u, CHANNELS_RESULT_UNKNOWN));
    for (uint32_t again = 0; again < 40u; again++) CHECK(test, burst_ended(1u, CHANNELS_RESULT_LIVE));
    CHECK_EQ_U64(test, publications_bench_book()->pending_count, 3u);
    CHECK(test, burst_drain());
    CHECK_EQ_U64(test, burst_record(1u, EDITORIAL_MODE_API)->state, EDITORIAL_PUB_LIVE_STATE);
}

static void t_burst_a_post_that_is_live_wins_over_a_refusal(ctest_t *test) {
    CHECK(test, publications_bench_open());
    CHECK(test, burst_started(1u));
    CHECK(test, burst_started(2u));
    CHECK(test, burst_ended(1u, CHANNELS_RESULT_CONTENT_REFUSED));
    CHECK(test, burst_ended(1u, CHANNELS_RESULT_LIVE));
    CHECK(test, burst_ended(2u, CHANNELS_RESULT_LIVE));
    CHECK(test, burst_ended(2u, CHANNELS_RESULT_CONTENT_REFUSED));
    CHECK_EQ_U64(test, publications_bench_book()->pending_count, 4u);
    CHECK(test, burst_drain());
    CHECK_EQ_U64(test, burst_record(1u, EDITORIAL_MODE_API)->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, burst_record(2u, EDITORIAL_MODE_API)->state, EDITORIAL_PUB_LIVE_STATE);
}

static bool burst_job_opened(uint32_t num) {
    editorial_pub_due due = bench_make_due(num, 1u, BURST_CHANNEL, EDITORIAL_MODE_DESK);
    assist_job_opened opened = {.channel = BURST_CHANNEL};
    memcpy(opened.pub_id, due.pub_id, sizeof opened.pub_id);
    memcpy(opened.job_id, due.post_id, sizeof opened.job_id);
    return bench_fold_event(BURST_JOB_OPENED, &opened, sizeof opened);
}

static bool burst_job_claimed(uint32_t num) {
    editorial_pub_due due = bench_make_due(num, 1u, BURST_CHANNEL, EDITORIAL_MODE_DESK);
    assist_job_claimed claimed = {.lease_end_utc = 1797000900, .lease_seq = 7};
    memcpy(claimed.job_id, due.post_id, sizeof claimed.job_id);
    return bench_fold_event(BURST_JOB_CLAIMED, &claimed, sizeof claimed);
}

static void t_burst_an_open_desk_job_keeps_its_link(ctest_t *test) {
    editorial_pub_due due;
    CHECK(test, publications_bench_open());
    for (uint32_t num = 1; num <= BURST_JOBS; num++) {
        due = bench_make_due(num, 1u, BURST_CHANNEL, EDITORIAL_MODE_DESK);
        CHECK(test, num == 1u ? bench_fold_due(&due) : bench_seed_to_state(&due, EDITORIAL_PUB_LIVE_STATE, 0));
        CHECK(test, burst_job_opened(num));
    }
    CHECK(test, burst_job_claimed(1u));
    CHECK(test, burst_drain());
    CHECK_EQ_U64(test, burst_record(1u, EDITORIAL_MODE_DESK)->state, EDITORIAL_PUB_IN_FLIGHT_STATE);
}

CTEST_SUITE("publications_burst",
            {"sixty_four_ends_in_one_step_are_all_kept", t_burst_sixty_four_ends_in_one_step_are_all_kept},
            {"every_live_post_keeps_its_own_id", t_burst_every_live_post_keeps_its_own_id},
            {"the_list_has_a_place_for_every_kind_of_every_post", t_burst_the_list_has_a_place_for_every_kind_of_every_post},
            {"a_post_that_is_live_wins_over_a_refusal", t_burst_a_post_that_is_live_wins_over_a_refusal},
            {"an_open_desk_job_keeps_its_link", t_burst_an_open_desk_job_keeps_its_link})
