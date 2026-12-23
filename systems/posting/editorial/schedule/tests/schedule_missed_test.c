#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/tests/schedule_bench.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { MISSED_LIMIT_S = 21600, MISSED_POST = 5, MISSED_CHANNEL = 3 };

static schedule_tick_result missed_result;
static schedule_state missed_copy;

static bool missed_open(void) {
    return sched_bench_open() && sched_bench_approve(MISSED_POST, 1u, 7u) &&
           sched_bench_schedule(MISSED_POST, 1u, MISSED_CHANNEL, SCHED_BENCH_START_UTC + 100);
}

static bool missed_tick(uint32_t advance_s, uint32_t at_s) {
    clock_tick tick;
    ev_head head;
    sched_bench_advance_s(advance_s);
    head = sched_bench_tick_head(at_s, &tick);
    return schedule_on_tick(sched_bench_state(), &head, &tick, &missed_result);
}

static bool missed_fold(int64_t due_utc) {
    editorial_post_missed event = {.due_utc = due_utc, .revision = 1u, .channel = MISSED_CHANNEL};
    sched_bench_post_id(event.post_id, MISSED_POST);
    return sched_bench_record_event(EDITORIAL_POST_MISSED, &event, sizeof event, sched_bench_now_utc() * 1000000);
}

static bool missed_hand_over(int64_t due_utc) {
    editorial_pub_due event = {.due_utc = due_utc, .revision = 1u, .channel = MISSED_CHANNEL, .mode = 1u};
    sched_bench_post_id(event.post_id, MISSED_POST);
    return publications_key(event.post_id, 1u, MISSED_CHANNEL, event.pub_id) && sched_bench_fold_pub_due(&event);
}

static uint32_t missed_told(ctest_t *test, const editorial_pub_failed *more) {
    editorial_pub_failed failed = *more;
    evtest_event event = {.kind = EDITORIAL_PUB_FAILED, .len = sizeof failed, .payload = &failed, .stored = true,
                          .time_us = sched_bench_now_utc() * 1000000};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    failed.channel = MISSED_CHANNEL;
    sched_bench_post_id(post_id, MISSED_POST);
    CHECK(test, publications_key(post_id, 1u, MISSED_CHANNEL, failed.pub_id));
    CHECK_EQ_I64(test, evtest_kit_deliver(sched_bench_kit(), &event), EVTEST_OK);
    return evtest_output_count(&sched_bench_kit()->bench);
}

static void test_a_missed_post_is_planned_again_and_leaves_once(ctest_t *test) {
    CHECK(test, missed_open());
    CHECK(test, missed_tick(MISSED_LIMIT_S + 101u, MISSED_LIMIT_S + 101u));
    CHECK_EQ_U64(test, missed_result.missed_count, 1u);
    CHECK(test, missed_fold(SCHED_BENCH_START_UTC + 100));
    CHECK_EQ_U64(test, schedule_scheduled_count(sched_bench_state()), 0u);
    CHECK(test, sched_bench_schedule(MISSED_POST, 1u, MISSED_CHANNEL, sched_bench_now_utc() + 10));
    CHECK_EQ_U64(test, schedule_scheduled_count(sched_bench_state()), 1u);
    CHECK(test, missed_tick(10u, MISSED_LIMIT_S + 111u));
    CHECK_EQ_U64(test, missed_result.due_count, 1u);
    CHECK(test, missed_hand_over(sched_bench_now_utc()));
    CHECK(test, missed_tick(10u, MISSED_LIMIT_S + 121u));
    CHECK_EQ_U64(test, missed_result.due_count, 0u);
}

static void test_a_post_refused_at_sending_is_told_and_leaves_once_more(ctest_t *test) {
    CHECK(test, missed_open());
    CHECK(test, missed_hand_over(SCHED_BENCH_START_UTC + 100));
    sched_bench_advance_s(MISSED_LIMIT_S + 101u);
    CHECK_EQ_U64(test, missed_told(test, &(editorial_pub_failed){.actor = EDITORIAL_PUB_ACTOR_SYSTEM}), 1u);
    CHECK(test, missed_fold(SCHED_BENCH_START_UTC + 100));
    CHECK_EQ_U64(test, missed_told(test, &(editorial_pub_failed){.actor = EDITORIAL_PUB_ACTOR_SYSTEM}), 0u);
    CHECK(test, sched_bench_schedule(MISSED_POST, 1u, MISSED_CHANNEL, sched_bench_now_utc() + 10));
    CHECK(test, missed_tick(10u, 50u));
    CHECK_EQ_U64(test, missed_result.due_count, 1u);
    CHECK(test, missed_hand_over(sched_bench_now_utc()));
    CHECK(test, missed_tick(10u, 60u));
    CHECK_EQ_U64(test, missed_result.due_count, 0u);
    CHECK(test, sched_bench_log_replay(&missed_copy));
    CHECK_EQ_U64(test, schedule_scheduled_count(&missed_copy), 0u);
}

static void test_other_failures_are_not_called_missed(ctest_t *test) {
    CHECK(test, missed_open());
    CHECK(test, missed_hand_over(SCHED_BENCH_START_UTC + 100));
    sched_bench_advance_s(MISSED_LIMIT_S + 100u);
    CHECK_EQ_U64(test, missed_told(test, &(editorial_pub_failed){.actor = EDITORIAL_PUB_ACTOR_SYSTEM}), 0u);
    sched_bench_advance_s(1u);
    CHECK_EQ_U64(test, missed_told(test, &(editorial_pub_failed){.actor = EDITORIAL_PUB_ACTOR_SYSTEM,
                                                                 .http_status = 400u}), 0u);
    CHECK_EQ_U64(test, missed_told(test, &(editorial_pub_failed){.actor = EDITORIAL_PUB_ACTOR_SYSTEM, .outcome = 3u}), 0u);
    CHECK_EQ_U64(test, missed_told(test, &(editorial_pub_failed){.actor = EDITORIAL_PUB_ACTOR_PERSON}), 0u);
    CHECK(test, sched_bench_channel_set(MISSED_CHANNEL, EDITORIAL_MODE_MANUAL, 1u));
    CHECK_EQ_U64(test, missed_told(test, &(editorial_pub_failed){.actor = EDITORIAL_PUB_ACTOR_SYSTEM}), 0u);
}

static void test_a_post_on_its_way_cannot_be_planned_again(ctest_t *test) {
    CHECK(test, missed_open());
    CHECK(test, missed_hand_over(SCHED_BENCH_START_UTC + 100));
    (void)sched_bench_schedule(MISSED_POST, 1u, MISSED_CHANNEL, SCHED_BENCH_START_UTC + 200);
    CHECK_EQ_U64(test, schedule_scheduled_count(sched_bench_state()), 0u);
    CHECK(test, missed_tick(300u, 300u));
    CHECK_EQ_U64(test, missed_result.due_count, 0u);
}

static void test_only_an_event_has_begun(ctest_t *test) {
    posts_entry *post;
    CHECK(test, missed_open());
    post = sched_bench_post(MISSED_POST);
    CHECK(test, missed_hand_over(SCHED_BENCH_START_UTC + 100));
    post->event_start_utc = SCHED_BENCH_START_UTC + 150;
    sched_bench_advance_s(200u);
    CHECK_EQ_U64(test, missed_told(test, &(editorial_pub_failed){.actor = EDITORIAL_PUB_ACTOR_SYSTEM}), 1u);
    posting_approval_mark_no_event(post->event_id);
    CHECK_EQ_U64(test, missed_told(test, &(editorial_pub_failed){.actor = EDITORIAL_PUB_ACTOR_SYSTEM}), 0u);
}

CTEST_SUITE("schedule_missed",
            {"only_an_event_has_begun", test_only_an_event_has_begun},
            {"a_missed_post_is_planned_again_and_leaves_once", test_a_missed_post_is_planned_again_and_leaves_once},
            {"a_post_refused_at_sending_is_told_and_leaves_once_more",
             test_a_post_refused_at_sending_is_told_and_leaves_once_more},
            {"other_failures_are_not_called_missed", test_other_failures_are_not_called_missed},
            {"a_post_on_its_way_cannot_be_planned_again", test_a_post_on_its_way_cannot_be_planned_again})
