#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { SHORT_MS = 5000, LONG_MS = 10000, WRITE_MS = 15000, HEAD_TAG = 3, HEAD_PARTY = 4 };

static const uint16_t first_of[D1_SYNC_STREAMS] = {D1_OP_RESV_CHANGED, D1_OP_EVENTS, D1_OP_SERIES,
                                                   D1_OP_RESV_ALL, D1_OP_RESV_MISSING, D1_OP_EVENT_CONTENT};

static d1_sync_sync image;

static uint32_t limit_now(uint16_t operation) {
    outcall_want want;
    image.left_s[D1_SYNC_COUNT_RETRY] = 0;
    image.left_s[D1_SYNC_COUNT_HOLD] = 0;
    if (!d1_sync_bench_preset(&image) || d1_sync_bench_tick_deliver(0) != EVTEST_OK) return 0;
    if (!d1_sync_bench_output(D1_OUTCALL_WANT, &want, sizeof want) || want.operation != operation) return 0;
    return want.budget_ms;
}

static uint32_t limit_of(uint32_t stream) {
    if (!d1_sync_bench_quiet()) return 0;
    image = *d1_sync_bench_sync();
    for (uint32_t index = 0; index < D1_SYNC_STREAMS; index++) image.stream[index].going = D1_SYNC_GOING_NO;
    image.left_s[D1_SYNC_COUNT_DUE + stream] = 0;
    return limit_now(first_of[stream]);
}

static bool ends(uint32_t stream, uint8_t outcome) {
    const d1_done_page last = bench_page_done(D1_DONE_ROWS, 1, BENCH_EVENT_TAG);
    return bench_open_call(first_of[stream], NULL) && bench_end(outcome, 0, 0, &last);
}

static bool row_holds(uint32_t stream) {
    static const uint32_t limits[] = {SHORT_MS, SHORT_MS, LONG_MS, SHORT_MS, SHORT_MS, LONG_MS};
    for (uint32_t index = 0; index < sizeof limits / sizeof limits[0]; index++) {
        if (limit_of(stream) != limits[index] || !ends(stream, OUTCALL_OUTCOME_TIMEOUT)) return false;
    }
    return true;
}

static void t_every_read_waits_short_short_long(ctest_t *test) {
    for (uint32_t stream = 0; stream < D1_SYNC_STREAMS; stream++) {
        CHECK(test, d1_sync_bench_reset() && d1_sync_bench_event(BENCH_EVENT_TAG));
        CHECK(test, d1_sync_bench_mirror(HEAD_TAG, BENCH_NOW - 900, BENCH_PARTY) && row_holds(stream));
    }
}

static void t_a_quick_answer_between_does_not_keep_a_slow_list_short(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    for (uint32_t round = 0; round < 2; round++) {
        CHECK_EQ_U64(test, limit_of(D1_SYNC_STREAM_EVENTS), SHORT_MS);
        CHECK(test, ends(D1_SYNC_STREAM_EVENTS, OUTCALL_OUTCOME_TIMEOUT));
        CHECK(test, ends(D1_SYNC_STREAM_RESV_CHANGED, OUTCALL_OUTCOME_OK));
    }
    CHECK_EQ_U64(test, limit_of(D1_SYNC_STREAM_RESV_CHANGED), SHORT_MS);
    CHECK_EQ_U64(test, limit_of(D1_SYNC_STREAM_EVENTS), LONG_MS);
}

static bool page_answered(uint32_t stream) {
    const d1_done_page page = bench_page_done(D1_DONE_ROWS, D1_SYNC_EVENTS_PAGE, HEAD_TAG);
    if (!bench_open_call(first_of[stream], NULL) || !bench_end(OUTCALL_OUTCOME_OK, 0, 0, &page)) return false;
    return d1_sync_bench_sync()->stream[stream].going != D1_SYNC_GOING_NO;
}

static bool second_page_ends(uint32_t limit, uint8_t outcome) {
    static const uint32_t stream = D1_SYNC_STREAM_EVENTS;
    const d1_done_page last = bench_page_done(D1_DONE_ROWS, 1, BENCH_EVENT_TAG);
    if (limit_of(stream) == 0 || !page_answered(stream)) return false;
    image = *d1_sync_bench_sync();
    if (limit_now(D1_OP_EVENTS) != limit) return false;
    return bench_open_call(D1_OP_EVENTS, image.stream[stream].next) && bench_end(outcome, 0, 0, &last);
}

static void t_a_slow_second_page_gets_its_long_try(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    CHECK(test, second_page_ends(SHORT_MS, OUTCALL_OUTCOME_TIMEOUT));
    CHECK(test, second_page_ends(SHORT_MS, OUTCALL_OUTCOME_TIMEOUT));
    CHECK(test, second_page_ends(LONG_MS, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, d1_sync_bench_sync()->stream[D1_SYNC_STREAM_EVENTS].going, D1_SYNC_GOING_NO);
    CHECK_EQ_U64(test, limit_of(D1_SYNC_STREAM_EVENTS), SHORT_MS);
}

static void t_an_answer_and_a_new_start_begin_the_count_again(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    for (uint32_t round = 0; round < 2; round++) CHECK(test, ends(D1_SYNC_STREAM_EVENTS, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, limit_of(D1_SYNC_STREAM_EVENTS), LONG_MS);
    CHECK(test, ends(D1_SYNC_STREAM_EVENTS, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, limit_of(D1_SYNC_STREAM_EVENTS), SHORT_MS);
    for (uint32_t round = 0; round < 2; round++) CHECK(test, ends(D1_SYNC_STREAM_EVENTS, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_I64(test, d1_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, limit_of(D1_SYNC_STREAM_EVENTS), SHORT_MS);
}

static uint32_t change_limit(uint8_t phase, uint32_t late) {
    outside_venue_outbound change;
    if (!d1_sync_bench_reset() || !d1_sync_bench_event(BENCH_EVENT_TAG)) return 0;
    if (!d1_sync_bench_mirror(HEAD_TAG, BENCH_NOW - 900, BENCH_PARTY) || !bench_request_party(HEAD_TAG, 1, HEAD_PARTY)) return 0;
    if (!d1_sync_bench_quiet() || !outside_venue_next_outbound(bench_venue(), &change)) return 0;
    image = *d1_sync_bench_sync();
    image.push_change = change.request.change;
    image.push_phase = phase;
    image.late = late;
    return limit_now(phase == D1_SYNC_PHASE_PUSH ? D1_OP_PUSH : D1_OP_CHECK);
}

static void t_a_write_keeps_its_own_limit(ctest_t *test) {
    CHECK_EQ_U64(test, change_limit(D1_SYNC_PHASE_PUSH, 0), WRITE_MS);
    CHECK_EQ_U64(test, change_limit(D1_SYNC_PHASE_PUSH, UINT32_MAX), WRITE_MS);
    CHECK_EQ_U64(test, change_limit(D1_SYNC_PHASE_CHECK, 0), SHORT_MS);
    CHECK_EQ_U64(test, change_limit(D1_SYNC_PHASE_CHECK, UINT32_MAX), LONG_MS);
}

CTEST_SUITE("d1_sync_patience",
            {"every_read_waits_short_short_long", t_every_read_waits_short_short_long},
            {"a_quick_answer_between_does_not_keep_a_slow_list_short",
             t_a_quick_answer_between_does_not_keep_a_slow_list_short},
            {"a_slow_second_page_gets_its_long_try", t_a_slow_second_page_gets_its_long_try},
            {"an_answer_and_a_new_start_begin_the_count_again", t_an_answer_and_a_new_start_begin_the_count_again},
            {"a_write_keeps_its_own_limit", t_a_write_keeps_its_own_limit})
