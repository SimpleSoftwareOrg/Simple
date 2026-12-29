#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { MOVED = 3, MOVED_TOKEN_LIFE_S = 3599, MOVED_QUOTA = 100, MOVED_LATER_S = 3000 };

typedef struct moved_answer {
    uint8_t service;
    uint8_t outcome;
    uint16_t status;
    channels_done_arg arg;
} moved_answer;

static const moved_answer moved_refusals[] = {
    {CHANNELS_SERVICE_BOT, OUTCALL_OUTCOME_NOT_CONFIGURED, 0, {.flags = CHANNELS_DONE_FLAG_NOT_SENT}},
    {CHANNELS_SERVICE_BOT, OUTCALL_OUTCOME_UNAUTHORIZED, 401, {.flags = CHANNELS_DONE_FLAG_EXCHANGED}},
    {CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED, 0, {.flags = CHANNELS_DONE_FLAG_NOT_SENT}},
    {CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_UNAUTHORIZED, 401, {.flags = CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_REFRESH}},
};

static void moved_is_answered(ctest_t *test, const outcall_want *want, const moved_answer *answer) {
    outcall_done done = bench_make_done(want->call, answer->service, want->operation, answer->outcome);
    done.http_status = answer->status;
    done = bench_done_with_arg(&done, &answer->arg);
    CHECK(test, bench_answer(&done));
}

static outcall_want moved_next(ctest_t *test, uint32_t missed, uint16_t operation) {
    outcall_want want = {0};
    CHECK(test, bench_tick(missed));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, operation);
    return want;
}

static outcall_want moved_after_a_pause(ctest_t *test, uint32_t missed, uint16_t operation) {
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0u);
    return moved_next(test, missed, operation);
}

static void moved_to(ctest_t *test, uint8_t service, uint16_t flags) {
    CHECK(test, bench_add_tokenless_channel(MOVED, service, EDITORIAL_CLASS_LISTING, flags));
    CHECK(test, bench_set_switch(MOVED, 1));
}

static void moved_away(ctest_t *test, uint8_t service) {
    CHECK(test, bench_leaves(MOVED));
    moved_to(test, service, 0);
}

static void moved_open(ctest_t *test, uint8_t service, uint16_t flags) {
    CHECK(test, chan_sync_bench_open());
    moved_to(test, service, flags);
    CHECK(test, bench_queue_pub(10u, MOVED, EDITORIAL_MODE_API));
}

static outcall_want moved_send_by(ctest_t *test, uint8_t service) {
    const moved_answer token = {service, OUTCALL_OUTCOME_OK, 200,
                                {.flags = CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_CAPTURED, .expires_in_s = MOVED_TOKEN_LIFE_S}};
    outcall_want want;
    moved_open(test, service, 0);
    if (service == CHANNELS_SERVICE_BUSINESS) {
        want = moved_next(test, 0, CHANNELS_OP_TOKEN_REFRESH);
        moved_is_answered(test, &want, &token);
    }
    return moved_next(test, 0, CHANNELS_OP_SEND);
}

static void moved_ended(ctest_t *test, uint8_t result) {
    channels_ended ended = {0};
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1u);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, result);
}

static void moved_goes_on(ctest_t *test) {
    moved_ended(test, CHANNELS_RESULT_QUEUE_BUSY);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0u);
    CHECK_EQ_U64(test, chan_sync_channel_of(bench_book(), MOVED)->halted, 0u);
}

static void t_a_send_refused_by_the_service_before_goes_again(ctest_t *test) {
    for (size_t index = 0; index < sizeof moved_refusals / sizeof moved_refusals[0]; index++) {
        outcall_want want = moved_send_by(test, moved_refusals[index].service);
        moved_away(test, CHANNELS_SERVICE_BROADCAST);
        bench_set_time_s(BENCH_BASE_TIME_S + MOVED_LATER_S);
        moved_is_answered(test, &want, &moved_refusals[index]);
        moved_goes_on(test);
        want = moved_after_a_pause(test, 0, CHANNELS_OP_SEND);
        CHECK_EQ_U64(test, want.service, CHANNELS_SERVICE_BROADCAST);
    }
}

static void t_a_send_refused_by_the_service_of_now_still_stops(ctest_t *test) {
    for (size_t index = 0; index < 2u; index++) {
        const outcall_want want = moved_send_by(test, moved_refusals[index].service);
        moved_is_answered(test, &want, &moved_refusals[index]);
        moved_ended(test, CHANNELS_RESULT_AUTH_REFUSED);
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 1u);
        CHECK_EQ_U64(test, chan_sync_channel_of(bench_book(), MOVED)->halted, 1u);
    }
}

static void t_a_look_refused_by_the_service_before_goes_again(ctest_t *test) {
    const moved_answer lost = {.service = CHANNELS_SERVICE_BOT, .outcome = OUTCALL_OUTCOME_LOST};
    for (size_t index = 0; index < 2u; index++) {
        outcall_want want = moved_send_by(test, CHANNELS_SERVICE_BOT);
        moved_is_answered(test, &want, &lost);
        want = moved_after_a_pause(test, 59, CHANNELS_OP_CHECK);
        moved_away(test, CHANNELS_SERVICE_BROADCAST);
        moved_is_answered(test, &want, &moved_refusals[index]);
        moved_goes_on(test);
        (void)moved_after_a_pause(test, 0, CHANNELS_OP_CHECK);
    }
}

static void t_a_container_of_the_service_before_is_no_live_post(ctest_t *test) {
    const moved_answer quota = {CHANNELS_SERVICE_PHOTO_NET, OUTCALL_OUTCOME_OK, 200,
                                {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .expires_in_s = MOVED_QUOTA}};
    moved_answer made = {CHANNELS_SERVICE_PHOTO_NET, OUTCALL_OUTCOME_OK, 200,
                         {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 5, .remote_id = "ctr42"}};
    outcall_want want;
    moved_open(test, CHANNELS_SERVICE_PHOTO_NET, EDITORIAL_CHAN_TWO_STEP);
    want = moved_next(test, 0, CHANNELS_OP_CHECK);
    moved_is_answered(test, &want, &quota);
    want = moved_next(test, 0, CHANNELS_OP_SEND);
    moved_away(test, CHANNELS_SERVICE_BROADCAST);
    moved_is_answered(test, &want, &made);
    moved_goes_on(test);
    want = moved_after_a_pause(test, 0, CHANNELS_OP_SEND);
    made.service = CHANNELS_SERVICE_BROADCAST;
    moved_is_answered(test, &want, &made);
    moved_ended(test, CHANNELS_RESULT_LIVE);
}

CTEST_SUITE("chan_sync_new_service",
            {"a_send_refused_by_the_service_before_goes_again", t_a_send_refused_by_the_service_before_goes_again},
            {"a_send_refused_by_the_service_of_now_still_stops", t_a_send_refused_by_the_service_of_now_still_stops},
            {"a_look_refused_by_the_service_before_goes_again", t_a_look_refused_by_the_service_before_goes_again},
            {"a_container_of_the_service_before_is_no_live_post", t_a_container_of_the_service_before_is_no_live_post})
