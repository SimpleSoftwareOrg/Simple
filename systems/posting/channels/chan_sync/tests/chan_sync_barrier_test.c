#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { BARRIER_CHANNEL = 1, BARRIER_NUM = 7, BARRIER_REVISION = 2, BARRIER_REMOTE = 2,
       BARRIER_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

static void barrier_open(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(BARRIER_CHANNEL, 1, EDITORIAL_CLASS_RECORD_ONLY, BARRIER_CAN_BOTH));
    CHECK(test, bench_set_switch(BARRIER_CHANNEL, 1));
}

static void barrier_ask(ctest_t *test, uint8_t operation) {
    editorial_pub_follow_op event = {.revision = BARRIER_REVISION, .operation = operation, .channel = BARRIER_CHANNEL,
                                     .remote_id_bytes = BARRIER_REMOTE};
    unsigned char room[sizeof event + BARRIER_REMOTE];
    bench_make_id(event.pub_id, BARRIER_NUM);
    bench_make_id(event.old_pub_id, BARRIER_NUM);
    bench_make_id(event.post_id, BARRIER_NUM);
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, "42", BARRIER_REMOTE);
    CHECK(test, chan_sync_bench_step(BENCH_PUB_FOLLOW_KIND, room, sizeof room));
}

static void barrier_give_up(ctest_t *test, uint32_t num, uint32_t revision, uint8_t channel) {
    editorial_pub_follow_alert alert = {.revision = revision, .channel = channel, .reason = EDITORIAL_FOLLOW_ALERT_PERSON};
    bench_make_id(alert.pub_id, num);
    bench_make_id(alert.post_id, num);
    CHECK(test, chan_sync_bench_fold(BENCH_FOLLOW_ALERT_KIND, &alert, sizeof alert));
}

static uint32_t barrier_calls(ctest_t *test) {
    CHECK(test, bench_tick(0));
    return bench_count_kind(CHANNELS_OUTCALL_WANT);
}

static void t_barrier_what_a_person_has_does_not_leave(ctest_t *test) {
    static const uint8_t operations[] = {EDITORIAL_FOLLOW_OP_EDIT, EDITORIAL_FOLLOW_OP_DELETE};
    for (uint32_t index = 0; index < 2u; index++) {
        barrier_open(test);
        barrier_ask(test, operations[index]);
        barrier_give_up(test, BARRIER_NUM, BARRIER_REVISION, BARRIER_CHANNEL);
        CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), BARRIER_CHANNEL).total, 0);
        CHECK_EQ_U64(test, barrier_calls(test), 0);
        barrier_ask(test, operations[index]);
        CHECK_EQ_U64(test, barrier_calls(test), 1);
    }
}

static void t_barrier_another_alert_takes_nothing_out(ctest_t *test) {
    barrier_open(test);
    barrier_ask(test, EDITORIAL_FOLLOW_OP_DELETE);
    barrier_give_up(test, BARRIER_NUM + 1u, BARRIER_REVISION, BARRIER_CHANNEL);
    barrier_give_up(test, BARRIER_NUM, BARRIER_REVISION + 1u, BARRIER_CHANNEL);
    barrier_give_up(test, BARRIER_NUM, BARRIER_REVISION, BARRIER_CHANNEL + 1u);
    CHECK_EQ_U64(test, barrier_calls(test), 1);
    barrier_give_up(test, BARRIER_NUM, BARRIER_REVISION, BARRIER_CHANNEL);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), BARRIER_CHANNEL) != NULL);
}

static void t_barrier_a_post_with_its_time_stays(ctest_t *test) {
    barrier_open(test);
    CHECK(test, bench_queue_pub(BARRIER_NUM, BARRIER_CHANNEL, EDITORIAL_MODE_API));
    barrier_give_up(test, BARRIER_NUM + 1000u, 1u, BARRIER_CHANNEL);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), BARRIER_CHANNEL).total, 1);
}

static void t_barrier_a_lost_right_is_asked_at_the_call(ctest_t *test) {
    static const uint8_t operations[] = {EDITORIAL_FOLLOW_OP_EDIT, EDITORIAL_FOLLOW_OP_DELETE};
    static const uint16_t flags[] = {EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_CHAN_CAN_DELETE};
    for (uint32_t index = 0; index < 4u; index++) {
        const bool is_able = index / 2u == index % 2u;
        channels_ended ended = {0};
        barrier_open(test);
        barrier_ask(test, operations[index / 2u]);
        CHECK(test, bench_add_channel(BARRIER_CHANNEL, 1, EDITORIAL_CLASS_RECORD_ONLY, flags[index % 2u]));
        CHECK_EQ_U64(test, barrier_calls(test), is_able ? 1u : 0u);
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), is_able ? 0u : 1u);
        if (is_able) continue;
        CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
        CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_CONTENT_REFUSED);
        CHECK_EQ_U64(test, ended.call, 0);
        CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), BARRIER_CHANNEL).total, 0);
    }
}

CTEST_SUITE("chan_sync_barrier",
            {"what_a_person_has_does_not_leave", t_barrier_what_a_person_has_does_not_leave},
            {"another_alert_takes_nothing_out", t_barrier_another_alert_takes_nothing_out},
            {"a_post_with_its_time_stays", t_barrier_a_post_with_its_time_stays},
            {"a_lost_right_is_asked_at_the_call", t_barrier_a_lost_right_is_asked_at_the_call})
