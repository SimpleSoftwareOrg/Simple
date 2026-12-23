#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/tests/schedule_bench.h"

static schedule_tick_result due_result;

static void test_sizes_and_limits_are_pinned_by_value(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(schedule_entry), 32u);
    CHECK_EQ_U64(test, sizeof(schedule_channel), 8u);
    CHECK_EQ_U64(test, sizeof(schedule_wake), 24u);
    CHECK_EQ_U64(test, sizeof(schedule_state), 155848u);
    CHECK_EQ_U64(test, SCHEDULE_POSTS_CAP, 2048u);
    CHECK_EQ_U64(test, SCHEDULE_FIRED_CAP, 4096u);
    CHECK_EQ_U64(test, SCHEDULE_INDEX_SLOTS, 4096u);
    CHECK_EQ_U64(test, SCHEDULE_FIRED_INDEX_SLOTS, 8192u);
    CHECK_EQ_U64(test, SCHEDULE_DUE_BATCH_MAX, 16u);
    CHECK_EQ_U64(test, SCHEDULE_MISSED_DEFAULT_S, 21600u);
    CHECK_EQ_U64(test, SCHEDULE_MISSED_MIN_S, 60u);
    CHECK_EQ_U64(test, SCHEDULE_MISSED_MAX_S, 604800u);
}

static void test_approved_scheduled_post_becomes_due_at_exact_second(ctest_t *test) {
    clock_tick tick;
    ev_head head;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t expected_key[EDITORIAL_ID_BYTES];
    int64_t due_utc = SCHED_BENCH_START_UTC + 100;
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_approve(1u, 1u, 7u));
    CHECK(test, sched_bench_schedule(1u, 1u, 3u, due_utc));
    sched_bench_advance_s(99u);
    head = sched_bench_tick_head(99u, &tick);
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &due_result));
    CHECK_EQ_U64(test, due_result.due_count, 0u);
    CHECK_EQ_U64(test, due_result.wake.active, 1u);
    CHECK_EQ_I64(test, due_result.wake.due_utc, due_utc);
    CHECK_EQ_U64(test, due_result.wake.after_s, 1u);
    sched_bench_advance_s(1u);
    head = sched_bench_tick_head(100u, &tick);
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &due_result));
    CHECK_EQ_U64(test, due_result.due_count, 1u);
    CHECK_EQ_U64(test, due_result.missed_count, 0u);
    sched_bench_post_id(post_id, 1u);
    CHECK(test, publications_key(post_id, 1u, 3u, expected_key));
    CHECK_EQ_MEM(test, due_result.due[0].pub_id, 16u, expected_key, 16u);
    CHECK_EQ_I64(test, due_result.due[0].due_utc, due_utc);
    CHECK_EQ_U64(test, due_result.due[0].revision, 1u);
    CHECK_EQ_U64(test, due_result.due[0].channel, 3u);
    CHECK_EQ_U64(test, due_result.due[0].mode, 1u);
}

static bool seed_closed_posts(int64_t due_utc) {
    if (!sched_bench_approve(1u, 1u, 7u) || !sched_bench_schedule(1u, 1u, 1u, due_utc)) return false;
    if (!sched_bench_stale(1u, 1u, EDITORIAL_STALE_EVENT_CHANGED)) return false;
    if (!sched_bench_approve(2u, 1u, 7u) || !sched_bench_schedule(2u, 1u, 1u, due_utc)) return false;
    if (!sched_bench_withdraw(2u, 1u, EDITORIAL_ORIGIN_PERSON, EDITORIAL_WITHDRAW_PERSON)) return false;
    if (!sched_bench_approve(3u, 1u, 7u) || !sched_bench_schedule(3u, 1u, 1u, due_utc)) return false;
    return sched_bench_reject(3u, 1u, EDITORIAL_ORIGIN_SYSTEM, EDITORIAL_POST_REJECT_QUIET_DAY);
}

static void test_a_post_a_person_edits_never_becomes_due(ctest_t *test) {
    int64_t due_utc = SCHED_BENCH_START_UTC + 50;
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_approve(1u, 1u, 7u) && sched_bench_schedule(1u, 1u, 1u, due_utc));
    CHECK(test, sched_bench_stale(1u, 1u, EDITORIAL_STALE_MAX + 1));
    CHECK_EQ_U64(test, schedule_scheduled_count(sched_bench_state()), 1u);
    CHECK(test, sched_bench_stale(1u, 1u, EDITORIAL_STALE_PERSON_EDITS));
    CHECK_EQ_U64(test, schedule_scheduled_count(sched_bench_state()), 0u);
}

static void test_a_post_of_a_withheld_event_never_becomes_due(ctest_t *test) {
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_approve(1u, 1u, 7u) && sched_bench_schedule(1u, 1u, 1u, SCHED_BENCH_START_UTC + 50));
    CHECK(test, sched_bench_stale(1u, 1u, EDITORIAL_STALE_EVENT_WITHHELD));
    CHECK_EQ_U64(test, schedule_scheduled_count(sched_bench_state()), 0u);
}

static void test_stale_withdrawn_and_rejected_never_become_due(ctest_t *test) {
    clock_tick tick;
    ev_head head;
    int64_t due_utc = SCHED_BENCH_START_UTC + 50;
    CHECK(test, sched_bench_open());
    CHECK(test, seed_closed_posts(due_utc));
    CHECK_EQ_U64(test, schedule_scheduled_count(sched_bench_state()), 0u);
    sched_bench_advance_s(60u);
    head = sched_bench_tick_head(60u, &tick);
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &due_result));
    CHECK_EQ_U64(test, due_result.due_count, 0u);
    CHECK_EQ_U64(test, due_result.missed_count, 0u);
    CHECK_EQ_U64(test, due_result.wake.active, 0u);
}

static void test_unapproved_and_worker_requests_are_refused(ctest_t *test) {
    schedule_req request;
    schedule_result result;
    CHECK(test, sched_bench_open());
    memset(&request, 0, sizeof request);
    sched_bench_post_id(request.fact.post_id, 10u);
    request.fact.due_utc = SCHED_BENCH_START_UTC + 100;
    request.fact.revision = 1u;
    request.fact.channel = 1u;
    request.actor = EDITORIAL_ORIGIN_PERSON;
    CHECK(test, !schedule_request(sched_bench_state(), &request, &result));
    CHECK_EQ_U64(test, result.rejected.reason, EDITORIAL_REJECTED_BAD_TRANSITION);
    CHECK(test, sched_bench_approve(10u, 1u, 5u));
    request.actor = EDITORIAL_PUB_ACTOR_WORKER;
    CHECK(test, !schedule_request(sched_bench_state(), &request, &result));
    CHECK_EQ_U64(test, result.rejected.reason, EDITORIAL_REJECTED_BAD_TRANSITION);
    request.actor = EDITORIAL_ORIGIN_PERSON;
    CHECK(test, schedule_request(sched_bench_state(), &request, &result));
    CHECK(test, result.accepted);
    CHECK_EQ_I64(test, result.wake.due_utc, SCHED_BENCH_START_UTC + 100);
}

static bool approve_and_schedule(uint32_t post_num, int64_t due_utc) {
    return sched_bench_approve(post_num, 1u, 5u) && sched_bench_schedule(post_num, 1u, 1u, due_utc);
}

static void test_earlier_due_time_replaces_outstanding_wake(ctest_t *test) {
    schedule_wake wake;
    int64_t earliest = 0;
    CHECK(test, sched_bench_open());
    CHECK(test, approve_and_schedule(1u, SCHED_BENCH_START_UTC + 300));
    CHECK(test, schedule_want_wake(sched_bench_state(), &wake));
    CHECK_EQ_I64(test, wake.due_utc, SCHED_BENCH_START_UTC + 300);
    CHECK_EQ_U64(test, wake.replaces, 0u);
    CHECK(test, approve_and_schedule(2u, SCHED_BENCH_START_UTC + 500));
    CHECK(test, schedule_want_wake(sched_bench_state(), &wake));
    CHECK_EQ_I64(test, wake.due_utc, SCHED_BENCH_START_UTC + 300);
    CHECK_EQ_U64(test, wake.replaces, 0u);
    CHECK(test, approve_and_schedule(3u, SCHED_BENCH_START_UTC + 100));
    CHECK(test, schedule_want_wake(sched_bench_state(), &wake));
    CHECK_EQ_I64(test, wake.due_utc, SCHED_BENCH_START_UTC + 100);
    CHECK_EQ_U64(test, wake.replaces, 1u);
    CHECK(test, sched_bench_stale(3u, 1u, EDITORIAL_STALE_RULE_CHANGED));
    CHECK(test, schedule_earliest_due(sched_bench_state(), &earliest));
    CHECK_EQ_I64(test, earliest, SCHED_BENCH_START_UTC + 300);
}

static void test_reschedule_by_person_moves_due_time_and_wake(ctest_t *test) {
    schedule_req request;
    schedule_result result;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t stored_due = 0;
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_approve(4u, 1u, 9u));
    CHECK(test, sched_bench_schedule(4u, 1u, 2u, SCHED_BENCH_START_UTC + 400));
    memset(&request, 0, sizeof request);
    sched_bench_post_id(post_id, 4u);
    memcpy(request.fact.post_id, post_id, 16u);
    request.fact.revision = 1u;
    request.fact.channel = 2u;
    request.fact.due_utc = SCHED_BENCH_START_UTC + 800;
    request.actor = EDITORIAL_ORIGIN_SYSTEM;
    CHECK(test, !schedule_request(sched_bench_state(), &request, &result));
    request.actor = EDITORIAL_ORIGIN_PERSON;
    CHECK(test, schedule_request(sched_bench_state(), &request, &result));
    CHECK_EQ_I64(test, result.wake.due_utc, SCHED_BENCH_START_UTC + 800);
    CHECK_EQ_U64(test, result.wake.replaces, 1u);
    CHECK(test, sched_bench_schedule(4u, 1u, 2u, SCHED_BENCH_START_UTC + 800));
    CHECK(test, schedule_due_utc(sched_bench_state(), post_id, &stored_due));
    CHECK_EQ_I64(test, stored_due, SCHED_BENCH_START_UTC + 800);
}

static void test_channel_mode_is_copied_to_pub_due(ctest_t *test) {
    clock_tick tick;
    ev_head head;
    int64_t due_utc = SCHED_BENCH_START_UTC + 10;
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_channel_set(2u, EDITORIAL_MODE_MANUAL, 1u));
    CHECK(test, sched_bench_channel_desc(3u, EDITORIAL_MODE_DESK, 1u));
    CHECK_EQ_U64(test, schedule_channel_mode(sched_bench_state(), 1u), 1u);
    CHECK_EQ_U64(test, schedule_channel_mode(sched_bench_state(), 2u), 2u);
    CHECK_EQ_U64(test, schedule_channel_mode(sched_bench_state(), 3u), 3u);
    CHECK(test, sched_bench_approve(1u, 1u, 1u));
    CHECK(test, sched_bench_schedule(1u, 1u, 2u, due_utc));
    CHECK(test, sched_bench_approve(2u, 1u, 1u));
    CHECK(test, sched_bench_schedule(2u, 1u, 3u, due_utc));
    sched_bench_advance_s(10u);
    head = sched_bench_tick_head(10u, &tick);
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &due_result));
    CHECK_EQ_U64(test, due_result.due_count, 2u);
    CHECK_EQ_U64(test, due_result.due[0].mode, 2u);
    CHECK_EQ_U64(test, due_result.due[1].mode, 3u);
}

static void test_unsynced_tick_is_ignored(ctest_t *test) {
    clock_tick tick = {.at_s = 10u};
    ev_head head = {.time_us = INT64_MIN};
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_approve(1u, 1u, 1u));
    CHECK(test, sched_bench_schedule(1u, 1u, 1u, SCHED_BENCH_START_UTC));
    schedule_fold_tick(sched_bench_state(), &head, &tick);
    CHECK_EQ_U64(test, sched_bench_state()->has_tick, 0u);
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &due_result));
    CHECK(test, due_result.ignored);
    CHECK_EQ_U64(test, due_result.due_count, 0u);
    CHECK_EQ_U64(test, due_result.missed_count, 0u);
}

static void test_negative_utc_due_time_and_fold_rejections(ctest_t *test) {
    clock_tick tick = {.at_s = 5u};
    ev_head head = {.time_us = -1000001};
    editorial_post_scheduled bad;
    ev_head bad_head = {.kind = EDITORIAL_POST_SCHEDULED, .len = sizeof bad};
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_approve(1u, 1u, 1u));
    CHECK(test, sched_bench_schedule(1u, 1u, 1u, -2));
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &due_result));
    CHECK_EQ_U64(test, due_result.due_count, 1u);
    CHECK_EQ_I64(test, due_result.due[0].due_utc, -2);
    memset(&bad, 0, sizeof bad);
    sched_bench_post_id(bad.post_id, 1u);
    bad.revision = 1u;
    bad.channel = 1u;
    bad.reserved[0] = 1u;
    CHECK(test, !schedule_fold(sched_bench_state(), &bad_head, &bad));
    CHECK_EQ_U64(test, schedule_unapplied_count(sched_bench_state()), 1u);
}

static void test_clock_wake_fold_tracks_least_pending(ctest_t *test) {
    clock_wake first = {.after_s = 120u, .from_s = 1u};
    clock_wake second = {.after_s = 30u, .from_s = 2u};
    clock_wake third = {.after_s = 90u, .from_s = 3u};
    clock_tick tick = {.at_s = 40u};
    ev_head head = {.time_us = (int64_t)SCHED_BENCH_START_UTC * 1000000};
    CHECK(test, sched_bench_open());
    schedule_fold_wake(sched_bench_state(), &first);
    CHECK_EQ_U64(test, sched_bench_state()->wake_s, 120u);
    schedule_fold_wake(sched_bench_state(), &second);
    CHECK_EQ_U64(test, sched_bench_state()->wake_s, 30u);
    schedule_fold_wake(sched_bench_state(), &third);
    CHECK_EQ_U64(test, sched_bench_state()->wake_s, 30u);
    schedule_fold_tick(sched_bench_state(), &head, &tick);
    CHECK_EQ_U64(test, sched_bench_state()->wake_s, 0u);
    CHECK_EQ_U64(test, sched_bench_state()->wake_s_pending, 0u);
}

CTEST_SUITE("schedule_due",
    {"sizes_and_limits_are_pinned_by_value", test_sizes_and_limits_are_pinned_by_value},
    {"approved_scheduled_post_becomes_due_at_exact_second", test_approved_scheduled_post_becomes_due_at_exact_second},
    {"a_post_a_person_edits_never_becomes_due", test_a_post_a_person_edits_never_becomes_due},
    {"a_post_of_a_withheld_event_never_becomes_due", test_a_post_of_a_withheld_event_never_becomes_due},
    {"stale_withdrawn_and_rejected_never_become_due", test_stale_withdrawn_and_rejected_never_become_due},
    {"unapproved_and_worker_requests_are_refused", test_unapproved_and_worker_requests_are_refused},
    {"earlier_due_time_replaces_outstanding_wake", test_earlier_due_time_replaces_outstanding_wake},
    {"reschedule_by_person_moves_due_time_and_wake", test_reschedule_by_person_moves_due_time_and_wake},
    {"channel_mode_is_copied_to_pub_due", test_channel_mode_is_copied_to_pub_due},
    {"unsynced_tick_is_ignored", test_unsynced_tick_is_ignored},
    {"negative_utc_due_time_and_fold_rejections", test_negative_utc_due_time_and_fold_rejections},
    {"clock_wake_fold_tracks_least_pending", test_clock_wake_fold_tracks_least_pending})
