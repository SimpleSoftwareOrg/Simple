#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { PAUSED = 3, PAUSED_PUB = 10, PAUSED_QUIET_TICKS = 4, PAUSED_STATUS = 429 };

static void paused_serves(ctest_t *test, uint8_t service, uint16_t flags) {
    CHECK(test, bench_add_tokenless_channel(PAUSED, service, EDITORIAL_CLASS_LISTING, flags));
    CHECK(test, bench_set_switch(PAUSED, 1));
}

static outcall_want paused_next(ctest_t *test) {
    outcall_want want = {0};
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_SEND);
    return want;
}

static outcall_want paused_sent_by_the_bot(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    paused_serves(test, CHANNELS_SERVICE_BOT, 0);
    CHECK(test, bench_queue_pub(PAUSED_PUB, PAUSED, EDITORIAL_MODE_API));
    return paused_next(test);
}

static void paused_too_many_calls(ctest_t *test, const outcall_want *want, uint8_t result) {
    const channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    channels_ended ended = {0};
    outcall_done done = bench_make_done(want->call, CHANNELS_SERVICE_BOT, want->operation, OUTCALL_OUTCOME_LIMITED);
    done.http_status = PAUSED_STATUS;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, result);
}

static void paused_stays_quiet(ctest_t *test, uint32_t ticks) {
    for (uint32_t tick = 0; tick < ticks; tick++) {
        CHECK(test, bench_tick(0));
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0u);
    }
}

static void t_a_pause_of_the_service_before_does_not_hold_the_next(ctest_t *test) {
    const outcall_want want = paused_sent_by_the_bot(test);
    paused_too_many_calls(test, &want, CHANNELS_RESULT_RATE_LIMITED);
    paused_serves(test, CHANNELS_SERVICE_BROADCAST, 0);
    CHECK_EQ_U64(test, paused_next(test).service, CHANNELS_SERVICE_BROADCAST);
}

static void t_a_pause_stays_when_the_service_is_named_again(ctest_t *test) {
    const outcall_want want = paused_sent_by_the_bot(test);
    paused_too_many_calls(test, &want, CHANNELS_RESULT_RATE_LIMITED);
    paused_serves(test, CHANNELS_SERVICE_BOT, EDITORIAL_CHAN_CAN_EDIT);
    paused_stays_quiet(test, PAUSED_QUIET_TICKS);
}

static void t_a_pause_asked_for_after_the_change_holds_nothing(ctest_t *test) {
    const outcall_want want = paused_sent_by_the_bot(test);
    CHECK(test, bench_leaves(PAUSED));
    paused_serves(test, CHANNELS_SERVICE_BROADCAST, 0);
    paused_too_many_calls(test, &want, CHANNELS_RESULT_QUEUE_BUSY);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0u);
    paused_stays_quiet(test, 1);
    CHECK_EQ_U64(test, paused_next(test).service, CHANNELS_SERVICE_BROADCAST);
}

CTEST_SUITE("chan_sync_moved_pause",
            {"a_pause_of_the_service_before_does_not_hold_the_next", t_a_pause_of_the_service_before_does_not_hold_the_next},
            {"a_pause_stays_when_the_service_is_named_again", t_a_pause_stays_when_the_service_is_named_again},
            {"a_pause_asked_for_after_the_change_holds_nothing", t_a_pause_asked_for_after_the_change_holds_nothing})
