#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { MOVED = 3, MOVED_TOKEN_LIFE_S = 3599, MOVED_QUOTA = 100, MOVED_LATER_S = 3000, MOVED_QUIET_TICKS = 4,
       MOVED_MAY_CHANGE = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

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
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), MOVED)->halted, 0u);
}

static void moved_stays(ctest_t *test) {
    for (uint32_t tick = 0; tick < MOVED_QUIET_TICKS; tick++) {
        CHECK(test, bench_tick(1));
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0u);
    }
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

static const moved_answer moved_too_many = {CHANNELS_SERVICE_BOT, OUTCALL_OUTCOME_LIMITED, 429,
                                            {.flags = CHANNELS_DONE_FLAG_EXCHANGED}};

static void moved_is_told_to_wait(ctest_t *test) {
    const outcall_want want = moved_send_by(test, CHANNELS_SERVICE_BOT);
    moved_is_answered(test, &want, &moved_too_many);
    moved_ended(test, CHANNELS_RESULT_RATE_LIMITED);
    CHECK(test, chan_sync_channel_of(chan_sync_bench_book(), MOVED)->wait_s > MOVED_QUIET_TICKS);
}

static void t_a_pause_of_the_service_before_does_not_hold_the_next(ctest_t *test) {
    moved_is_told_to_wait(test);
    moved_to(test, CHANNELS_SERVICE_BROADCAST, 0);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), MOVED)->wait_s, 0u);
    CHECK_EQ_U64(test, moved_next(test, 0, CHANNELS_OP_SEND).service, CHANNELS_SERVICE_BROADCAST);
}

static void t_a_pause_stays_when_the_service_is_named_again(ctest_t *test) {
    moved_is_told_to_wait(test);
    moved_to(test, CHANNELS_SERVICE_BOT, MOVED_MAY_CHANGE);
    moved_stays(test);
}

static void t_a_pause_asked_for_after_the_change_holds_nothing(ctest_t *test) {
    const outcall_want want = moved_send_by(test, CHANNELS_SERVICE_BOT);
    moved_away(test, CHANNELS_SERVICE_BROADCAST);
    moved_is_answered(test, &want, &moved_too_many);
    moved_goes_on(test);
    CHECK_EQ_U64(test, moved_after_a_pause(test, 0, CHANNELS_OP_SEND).service, CHANNELS_SERVICE_BROADCAST);
}

static void t_a_send_refused_by_the_service_of_now_still_stops(ctest_t *test) {
    for (size_t index = 0; index < 2u; index++) {
        const outcall_want want = moved_send_by(test, moved_refusals[index].service);
        moved_is_answered(test, &want, &moved_refusals[index]);
        moved_ended(test, CHANNELS_RESULT_AUTH_REFUSED);
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 1u);
        CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), MOVED)->halted, 1u);
    }
}

static void t_a_send_that_failed_at_the_service_before_asks_a_person(ctest_t *test) {
    const moved_answer failed = {CHANNELS_SERVICE_BOT, OUTCALL_OUTCOME_UNAUTHORIZED, 500, {.flags = CHANNELS_DONE_FLAG_EXCHANGED}};
    const outcall_want want = moved_send_by(test, CHANNELS_SERVICE_BOT);
    moved_away(test, CHANNELS_SERVICE_BROADCAST);
    moved_is_answered(test, &want, &failed);
    moved_ended(test, CHANNELS_RESULT_AUTH_REFUSED);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 1u);
    moved_stays(test);
}

static outcall_want moved_change(ctest_t *test, uint8_t operation) {
    editorial_pub_follow_op event = {.revision = 2, .operation = operation, .channel = MOVED, .remote_id_bytes = 2};
    unsigned char room[sizeof event + 2];
    bench_make_id(event.pub_id, 11u);
    bench_make_id(event.old_pub_id, 11u);
    bench_make_id(event.post_id, 11u);
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, "42", 2);
    CHECK(test, chan_sync_bench_step(BENCH_PUB_FOLLOW_KIND, room, sizeof room));
    return moved_next(test, 0, operation == EDITORIAL_FOLLOW_OP_EDIT ? CHANNELS_OP_EDIT : CHANNELS_OP_DELETE);
}

static void t_a_change_refused_by_the_service_before_asks_a_person(ctest_t *test) {
    static const uint8_t operations[] = {EDITORIAL_FOLLOW_OP_EDIT, EDITORIAL_FOLLOW_OP_DELETE};
    static const uint8_t services[] = {CHANNELS_SERVICE_SOCIAL_FEED, CHANNELS_SERVICE_BUSINESS};
    for (uint32_t row = 0; row < 8u; row++) {
        outcall_want want;
        CHECK(test, chan_sync_bench_open());
        moved_to(test, CHANNELS_SERVICE_BOT, MOVED_MAY_CHANGE);
        want = moved_change(test, operations[row % 2u]);
        CHECK(test, bench_leaves(MOVED));
        moved_to(test, services[row / 2u % 2u], MOVED_MAY_CHANGE);
        moved_is_answered(test, &want, &moved_refusals[row / 4u]);
        moved_ended(test, CHANNELS_RESULT_AUTH_REFUSED);
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 1u);
        moved_stays(test);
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

static const moved_answer moved_token = {CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_OK, 200,
                                         {.flags = CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_CAPTURED, .expires_in_s = MOVED_TOKEN_LIFE_S}};
static const moved_answer moved_quota = {CHANNELS_SERVICE_PHOTO_NET, OUTCALL_OUTCOME_OK, 200,
                                         {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .expires_in_s = MOVED_QUOTA}};

static const moved_answer moved_absent = {CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_OK, 200,
                                          {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .check_verdict = CHANNELS_CHECK_ABSENT}};

static moved_answer moved_made(uint8_t service, uint32_t pictures) {
    return (moved_answer){service, OUTCALL_OUTCOME_OK, 200,
                          {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .expires_in_s = pictures, .remote_id_bytes = 5, .remote_id = "ctr42"}};
}

static uint8_t moved_step(const outcall_want *want) {
    channels_call_arg arg;
    memcpy(&arg, want->arg, sizeof arg);
    return arg.step;
}

static outcall_want moved_by_photo_net(ctest_t *test) {
    outcall_want want;
    moved_open(test, CHANNELS_SERVICE_PHOTO_NET, EDITORIAL_CHAN_TWO_STEP);
    want = moved_next(test, 0, CHANNELS_OP_CHECK);
    moved_is_answered(test, &want, &moved_quota);
    return moved_next(test, 0, CHANNELS_OP_SEND);
}

static outcall_want moved_by_business_queued_for_photo_net(ctest_t *test) {
    outcall_want want;
    moved_open(test, CHANNELS_SERVICE_PHOTO_NET, EDITORIAL_CHAN_TWO_STEP);
    moved_to(test, CHANNELS_SERVICE_BUSINESS, 0);
    want = moved_next(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    moved_is_answered(test, &want, &moved_token);
    want = moved_next(test, 0, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, want.service, CHANNELS_SERVICE_BUSINESS);
    return want;
}

static void t_a_container_of_the_service_before_is_no_live_post(ctest_t *test) {
    moved_answer made = moved_made(CHANNELS_SERVICE_PHOTO_NET, 0);
    outcall_want want = moved_by_photo_net(test);
    moved_away(test, CHANNELS_SERVICE_BROADCAST);
    moved_is_answered(test, &want, &made);
    moved_goes_on(test);
    want = moved_after_a_pause(test, 0, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, moved_step(&want), CHANNELS_STEP_SINGLE);
    made.service = CHANNELS_SERVICE_BROADCAST;
    moved_is_answered(test, &want, &made);
    moved_ended(test, CHANNELS_RESULT_LIVE);
}

static void t_a_picture_of_an_album_of_the_service_before_is_no_live_post(ctest_t *test) {
    const moved_answer made = moved_made(CHANNELS_SERVICE_PHOTO_NET, 2);
    channels_call_arg arg;
    outcall_want want = moved_by_photo_net(test);
    moved_is_answered(test, &want, &made);
    want = moved_next(test, 0, CHANNELS_OP_SEND);
    moved_away(test, CHANNELS_SERVICE_BROADCAST);
    moved_is_answered(test, &want, &made);
    moved_goes_on(test);
    want = moved_after_a_pause(test, 0, CHANNELS_OP_SEND);
    memcpy(&arg, want.arg, sizeof arg);
    CHECK_EQ_U64(test, arg.step, CHANNELS_STEP_SINGLE);
    CHECK_EQ_U64(test, arg.ref_bytes, 0u);
}

static void t_a_live_post_queued_for_two_steps_is_not_sent_again(ctest_t *test) {
    const moved_answer live = moved_made(CHANNELS_SERVICE_BUSINESS, 0);
    const outcall_want want = moved_by_business_queued_for_photo_net(test);
    moved_away(test, CHANNELS_SERVICE_BROADCAST);
    moved_is_answered(test, &want, &live);
    moved_ended(test, CHANNELS_RESULT_LIVE);
    moved_stays(test);
}

static void t_a_live_post_queued_for_two_steps_is_not_a_container_later(ctest_t *test) {
    const moved_answer live = moved_made(CHANNELS_SERVICE_BUSINESS, 0);
    const outcall_want want = moved_by_business_queued_for_photo_net(test);
    CHECK(test, bench_leaves(MOVED));
    moved_to(test, CHANNELS_SERVICE_PHOTO_NET, EDITORIAL_CHAN_TWO_STEP);
    moved_is_answered(test, &want, &live);
    moved_ended(test, CHANNELS_RESULT_LIVE);
    moved_stays(test);
}

static void t_a_look_that_finds_nothing_sends_no_second_post(ctest_t *test) {
    const moved_answer lost = {.service = CHANNELS_SERVICE_BUSINESS, .outcome = OUTCALL_OUTCOME_LOST};
    outcall_want want = moved_by_business_queued_for_photo_net(test);
    moved_is_answered(test, &want, &lost);
    want = moved_after_a_pause(test, 59, CHANNELS_OP_CHECK);
    moved_is_answered(test, &want, &moved_absent);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0u);
    (void)moved_after_a_pause(test, 119, CHANNELS_OP_CHECK);
}

static void t_a_post_queued_for_one_step_is_no_live_post_as_a_container(ctest_t *test) {
    const moved_answer made = moved_made(CHANNELS_SERVICE_PHOTO_NET, 0);
    outcall_want want;
    moved_open(test, CHANNELS_SERVICE_BOT, 0);
    moved_to(test, CHANNELS_SERVICE_PHOTO_NET, EDITORIAL_CHAN_TWO_STEP);
    want = moved_next(test, 0, CHANNELS_OP_CHECK);
    moved_is_answered(test, &want, &moved_quota);
    want = moved_next(test, 0, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, moved_step(&want), CHANNELS_STEP_CONTAINER);
    moved_is_answered(test, &want, &made);
    moved_ended(test, CHANNELS_RESULT_CONTAINER_READY);
    (void)moved_next(test, 0, CHANNELS_OP_PUBLISH_STEP);
}

static void moved_described(ctest_t *test, uint8_t service, uint16_t flags) {
    CHECK(test, bench_add_tokenless_channel(MOVED, service, EDITORIAL_CLASS_LISTING, flags));
}

static void t_a_container_is_no_live_post_for_a_person_either(ctest_t *test) {
    static const uint8_t modes[] = {EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_DESK};
    const moved_answer made = moved_made(CHANNELS_SERVICE_PHOTO_NET, 0);
    for (size_t index = 0; index < sizeof modes; index++) {
        const outcall_want want = moved_by_photo_net(test);
        CHECK(test, bench_leaves(MOVED));
        CHECK(test, bench_add_mode_channel(MOVED, modes[index], EDITORIAL_CLASS_LISTING));
        moved_is_answered(test, &want, &made);
        moved_ended(test, CHANNELS_RESULT_CONTAINER_READY);
        CHECK(test, bench_tick(0));
        moved_ended(test, CHANNELS_RESULT_CONTENT_REFUSED);
        moved_stays(test);
    }
}

static void t_a_container_is_no_live_post_when_the_flag_is_taken_away(ctest_t *test) {
    const moved_answer made = moved_made(CHANNELS_SERVICE_PHOTO_NET, 0);
    const outcall_want want = moved_by_photo_net(test);
    CHECK(test, bench_leaves(MOVED));
    moved_described(test, CHANNELS_SERVICE_PHOTO_NET, 0);
    moved_is_answered(test, &want, &made);
    moved_ended(test, CHANNELS_RESULT_CONTAINER_READY);
    (void)moved_next(test, 0, CHANNELS_OP_PUBLISH_STEP);
}

static void t_the_photo_network_takes_two_steps_without_the_flag(ctest_t *test) {
    const moved_answer made = moved_made(CHANNELS_SERVICE_PHOTO_NET, 0);
    outcall_want want;
    moved_open(test, CHANNELS_SERVICE_PHOTO_NET, 0);
    want = moved_next(test, 0, CHANNELS_OP_CHECK);
    moved_is_answered(test, &want, &moved_quota);
    want = moved_next(test, 0, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, moved_step(&want), CHANNELS_STEP_CONTAINER);
    moved_is_answered(test, &want, &made);
    moved_ended(test, CHANNELS_RESULT_CONTAINER_READY);
    (void)moved_next(test, 0, CHANNELS_OP_PUBLISH_STEP);
}

static void moved_lost_is_not_sent_again(ctest_t *test, const outcall_want *send) {
    const moved_answer lost = {.service = CHANNELS_SERVICE_BUSINESS, .outcome = OUTCALL_OUTCOME_LOST};
    outcall_want look;
    moved_is_answered(test, send, &lost);
    look = moved_after_a_pause(test, 59, CHANNELS_OP_CHECK);
    moved_is_answered(test, &look, &moved_absent);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0u);
    (void)moved_after_a_pause(test, 119, CHANNELS_OP_CHECK);
}

static outcall_want moved_by_business_with_the_wrong_flag(ctest_t *test) {
    outcall_want want;
    moved_open(test, CHANNELS_SERVICE_BUSINESS, EDITORIAL_CHAN_TWO_STEP);
    want = moved_next(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    moved_is_answered(test, &want, &moved_token);
    return moved_next(test, 0, CHANNELS_OP_SEND);
}

static void t_a_wrong_flag_makes_no_container_of_a_whole_post(ctest_t *test) {
    const moved_answer live = moved_made(CHANNELS_SERVICE_BUSINESS, 0);
    outcall_want want = moved_by_business_with_the_wrong_flag(test);
    CHECK_EQ_U64(test, moved_step(&want), CHANNELS_STEP_SINGLE);
    moved_is_answered(test, &want, &live);
    moved_ended(test, CHANNELS_RESULT_LIVE);
    moved_stays(test);
}

static void t_a_wrong_flag_put_right_sends_no_second_post(ctest_t *test) {
    const outcall_want want = moved_by_business_with_the_wrong_flag(test);
    CHECK(test, bench_leaves(MOVED));
    moved_described(test, CHANNELS_SERVICE_BUSINESS, 0);
    moved_lost_is_not_sent_again(test, &want);
}

static void moved_started_by_an_older_log(ctest_t *test, const outcall_want *want) {
    channels_started older = {.call = want->call, .attempt = 1, .operation = want->operation, .channel = MOVED,
                              .service = CHANNELS_SERVICE_BUSINESS, .step = CHANNELS_STEP_CONTAINER};
    bench_make_id(older.pub_id, 10u);
    CHECK(test, chan_sync_bench_fold(CHANNELS_STARTED, &older, sizeof older));
}

static void t_a_look_an_older_log_names_wrongly_sends_no_second_post(ctest_t *test) {
    const moved_answer lost = {.service = CHANNELS_SERVICE_BUSINESS, .outcome = OUTCALL_OUTCOME_LOST};
    outcall_want want = moved_by_business_with_the_wrong_flag(test);
    moved_started_by_an_older_log(test, &want);
    moved_is_answered(test, &want, &lost);
    want = moved_after_a_pause(test, 59, CHANNELS_OP_CHECK);
    moved_started_by_an_older_log(test, &want);
    moved_is_answered(test, &want, &moved_absent);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0u);
    (void)moved_after_a_pause(test, 119, CHANNELS_OP_CHECK);
}

static void t_a_container_an_older_log_names_wrongly_is_a_whole_post(ctest_t *test) {
    const outcall_want want = moved_by_business_with_the_wrong_flag(test);
    moved_started_by_an_older_log(test, &want);
    CHECK(test, bench_leaves(MOVED));
    moved_described(test, CHANNELS_SERVICE_BUSINESS, 0);
    moved_lost_is_not_sent_again(test, &want);
}

static void moved_hears_nothing(ctest_t *test) {
    moved_goes_on(test);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_QUOTA_FAILED), 0u);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), MOVED)->quota.call, 0u);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), MOVED)->fail_streak, 0u);
}

static void t_a_quota_of_the_service_before_stops_nothing(ctest_t *test) {
    static const moved_answer answers[] = {
        {CHANNELS_SERVICE_PHOTO_NET, OUTCALL_OUTCOME_UNAUTHORIZED, 401, {.flags = CHANNELS_DONE_FLAG_EXCHANGED}},
        {CHANNELS_SERVICE_PHOTO_NET, OUTCALL_OUTCOME_NOT_CONFIGURED, 0, {.flags = CHANNELS_DONE_FLAG_NOT_SENT}},
        {CHANNELS_SERVICE_PHOTO_NET, OUTCALL_OUTCOME_LIMITED, 429, {.flags = CHANNELS_DONE_FLAG_EXCHANGED}},
        {CHANNELS_SERVICE_PHOTO_NET, OUTCALL_OUTCOME_UNKNOWN, 503, {.flags = CHANNELS_DONE_FLAG_EXCHANGED}},
        {.service = CHANNELS_SERVICE_PHOTO_NET, .outcome = OUTCALL_OUTCOME_LOST},
        {CHANNELS_SERVICE_PHOTO_NET, OUTCALL_OUTCOME_OK, 200,
         {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .error_code = MOVED_QUOTA, .expires_in_s = MOVED_QUOTA}},
    };
    for (size_t index = 0; index < sizeof answers / sizeof answers[0]; index++) {
        outcall_want want;
        moved_open(test, CHANNELS_SERVICE_PHOTO_NET, EDITORIAL_CHAN_TWO_STEP);
        want = moved_next(test, 0, CHANNELS_OP_CHECK);
        moved_to(test, CHANNELS_SERVICE_BROADCAST, 0);
        moved_is_answered(test, &want, &answers[index]);
        moved_hears_nothing(test);
        CHECK_EQ_U64(test, moved_next(test, 0, CHANNELS_OP_SEND).service, CHANNELS_SERVICE_BROADCAST);
    }
}

static void t_a_token_side_of_the_service_before_stops_nothing(ctest_t *test) {
    static const uint8_t outcomes[] = {OUTCALL_OUTCOME_UNAUTHORIZED, OUTCALL_OUTCOME_NOT_CONFIGURED, OUTCALL_OUTCOME_LIMITED,
                                       OUTCALL_OUTCOME_UNKNOWN, OUTCALL_OUTCOME_LOST, OUTCALL_OUTCOME_BAD_ANSWER};
    for (size_t index = 0; index < sizeof outcomes; index++) {
        const moved_answer failed = {.service = CHANNELS_SERVICE_BUSINESS, .outcome = outcomes[index]};
        outcall_want want;
        moved_open(test, CHANNELS_SERVICE_BUSINESS, 0);
        want = moved_next(test, 0, CHANNELS_OP_TOKEN_REFRESH);
        moved_away(test, CHANNELS_SERVICE_BROADCAST);
        moved_is_answered(test, &want, &failed);
        moved_hears_nothing(test);
        CHECK_EQ_U64(test, moved_after_a_pause(test, 0, CHANNELS_OP_SEND).service, CHANNELS_SERVICE_BROADCAST);
    }
}

static void moved_ready_to_publish(ctest_t *test) {
    const moved_answer made = moved_made(CHANNELS_SERVICE_PHOTO_NET, 0);
    const outcall_want want = moved_by_photo_net(test);
    moved_is_answered(test, &want, &made);
    moved_ended(test, CHANNELS_RESULT_CONTAINER_READY);
}

static void moved_goes_whole(ctest_t *test) {
    const moved_answer live = moved_made(CHANNELS_SERVICE_BROADCAST, 0);
    channels_call_arg arg;
    outcall_want want;
    moved_to(test, CHANNELS_SERVICE_BROADCAST, 0);
    want = moved_next(test, 0, CHANNELS_OP_SEND);
    memcpy(&arg, want.arg, sizeof arg);
    CHECK_EQ_U64(test, want.service, CHANNELS_SERVICE_BROADCAST);
    CHECK_EQ_U64(test, arg.step, CHANNELS_STEP_SINGLE);
    CHECK_EQ_U64(test, arg.ref_bytes, 0u);
    moved_is_answered(test, &want, &live);
    moved_ended(test, CHANNELS_RESULT_LIVE);
    moved_stays(test);
}

static void t_a_ready_container_goes_to_another_service_as_a_whole_post(ctest_t *test) {
    moved_ready_to_publish(test);
    moved_goes_whole(test);
}

static void t_a_refused_publish_step_goes_to_another_service_as_a_whole_post(ctest_t *test) {
    const moved_answer refused = {CHANNELS_SERVICE_PHOTO_NET, OUTCALL_OUTCOME_UNAUTHORIZED, 400, {.flags = CHANNELS_DONE_FLAG_EXCHANGED}};
    outcall_want want;
    moved_ready_to_publish(test);
    want = moved_next(test, 0, CHANNELS_OP_PUBLISH_STEP);
    moved_is_answered(test, &want, &refused);
    moved_goes_whole(test);
}

static void t_a_lost_publish_step_does_not_go_to_another_service(ctest_t *test) {
    const moved_answer lost = {.service = CHANNELS_SERVICE_PHOTO_NET, .outcome = OUTCALL_OUTCOME_LOST};
    outcall_want want;
    moved_ready_to_publish(test);
    want = moved_next(test, 0, CHANNELS_OP_PUBLISH_STEP);
    moved_away(test, CHANNELS_SERVICE_BROADCAST);
    moved_is_answered(test, &want, &lost);
    want = moved_after_a_pause(test, 59, CHANNELS_OP_CHECK);
    moved_is_answered(test, &want, &moved_absent);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0u);
    (void)moved_after_a_pause(test, 119, CHANNELS_OP_CHECK);
}

CTEST_SUITE("chan_sync_new_service",
            {"a_pause_of_the_service_before_does_not_hold_the_next", t_a_pause_of_the_service_before_does_not_hold_the_next},
            {"a_pause_stays_when_the_service_is_named_again", t_a_pause_stays_when_the_service_is_named_again},
            {"a_pause_asked_for_after_the_change_holds_nothing", t_a_pause_asked_for_after_the_change_holds_nothing},
            {"a_send_refused_by_the_service_before_goes_again", t_a_send_refused_by_the_service_before_goes_again},
            {"a_send_refused_by_the_service_of_now_still_stops", t_a_send_refused_by_the_service_of_now_still_stops},
            {"a_send_that_failed_at_the_service_before_asks_a_person", t_a_send_that_failed_at_the_service_before_asks_a_person},
            {"a_change_refused_by_the_service_before_asks_a_person", t_a_change_refused_by_the_service_before_asks_a_person},
            {"a_look_refused_by_the_service_before_goes_again", t_a_look_refused_by_the_service_before_goes_again},
            {"a_container_of_the_service_before_is_no_live_post", t_a_container_of_the_service_before_is_no_live_post},
            {"a_picture_of_an_album_of_the_service_before_is_no_live_post", t_a_picture_of_an_album_of_the_service_before_is_no_live_post},
            {"a_live_post_queued_for_two_steps_is_not_sent_again", t_a_live_post_queued_for_two_steps_is_not_sent_again},
            {"a_live_post_queued_for_two_steps_is_not_a_container_later", t_a_live_post_queued_for_two_steps_is_not_a_container_later},
            {"a_look_that_finds_nothing_sends_no_second_post", t_a_look_that_finds_nothing_sends_no_second_post},
            {"a_post_queued_for_one_step_is_no_live_post_as_a_container", t_a_post_queued_for_one_step_is_no_live_post_as_a_container},
            {"a_container_is_no_live_post_for_a_person_either", t_a_container_is_no_live_post_for_a_person_either},
            {"a_container_is_no_live_post_when_the_flag_is_taken_away", t_a_container_is_no_live_post_when_the_flag_is_taken_away},
            {"the_photo_network_takes_two_steps_without_the_flag", t_the_photo_network_takes_two_steps_without_the_flag},
            {"a_wrong_flag_makes_no_container_of_a_whole_post", t_a_wrong_flag_makes_no_container_of_a_whole_post},
            {"a_wrong_flag_put_right_sends_no_second_post", t_a_wrong_flag_put_right_sends_no_second_post},
            {"a_container_an_older_log_names_wrongly_is_a_whole_post", t_a_container_an_older_log_names_wrongly_is_a_whole_post},
            {"a_quota_of_the_service_before_stops_nothing", t_a_quota_of_the_service_before_stops_nothing},
            {"a_token_side_of_the_service_before_stops_nothing", t_a_token_side_of_the_service_before_stops_nothing},
            {"a_ready_container_goes_to_another_service_as_a_whole_post",
             t_a_ready_container_goes_to_another_service_as_a_whole_post},
            {"a_refused_publish_step_goes_to_another_service_as_a_whole_post",
             t_a_refused_publish_step_goes_to_another_service_as_a_whole_post},
            {"a_lost_publish_step_does_not_go_to_another_service", t_a_lost_publish_step_does_not_go_to_another_service},
            {"a_look_an_older_log_names_wrongly_sends_no_second_post", t_a_look_an_older_log_names_wrongly_sends_no_second_post})
