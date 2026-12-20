#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/tests/schedule_bench.h"

static schedule_state cap_state;
static schedule_tick_result cap_result;

static void seed_direct_approved(schedule_state *state, uint32_t post_num, uint32_t revision) {
    editorial_post_approved approved;
    ev_head head = {.kind = EDITORIAL_POST_APPROVED, .len = sizeof approved,
                    .time_us = (int64_t)SCHED_BENCH_START_UTC * 1000000};
    memset(&approved, 0, sizeof approved);
    sched_bench_post_id(approved.post_id, post_num);
    approved.revision = revision;
    approved.person = 1u;
    approved.content_hash[0] = 1u;
    (void)schedule_fold(state, &head, &approved);
}

static void seed_direct_scheduled(schedule_state *state, uint32_t post_num, uint32_t revision, int64_t due_utc) {
    editorial_post_scheduled scheduled;
    ev_head head = {.kind = EDITORIAL_POST_SCHEDULED, .len = sizeof scheduled,
                    .time_us = (int64_t)SCHED_BENCH_START_UTC * 1000000};
    memset(&scheduled, 0, sizeof scheduled);
    sched_bench_post_id(scheduled.post_id, post_num);
    scheduled.revision = revision;
    scheduled.channel = 1u;
    scheduled.due_utc = due_utc;
    (void)schedule_fold(state, &head, &scheduled);
}

static void test_capacity_accepts_2048_posts_and_refuses_2049th(ctest_t *test) {
    schedule_req request;
    schedule_result result;
    editorial_post_approved extra;
    ev_head extra_head = {.kind = EDITORIAL_POST_APPROVED, .len = sizeof extra};
    schedule_init(&cap_state);
    for (uint32_t index = 1u; index <= 2048u; index++) {
        seed_direct_approved(&cap_state, index, 1u);
    }
    CHECK_EQ_U64(test, cap_state.post_count, 2048u);
    memset(&extra, 0, sizeof extra);
    sched_bench_post_id(extra.post_id, 2049u);
    extra.revision = 1u;
    extra.person = 1u;
    CHECK(test, !schedule_fold(&cap_state, &extra_head, &extra));
    CHECK_EQ_U64(test, schedule_unapplied_count(&cap_state), 1u);
    memset(&request, 0, sizeof request);
    memcpy(request.fact.post_id, extra.post_id, 16u);
    request.fact.revision = 1u;
    request.fact.channel = 1u;
    request.fact.due_utc = SCHED_BENCH_START_UTC + 100;
    request.actor = EDITORIAL_ORIGIN_PERSON;
    CHECK(test, !schedule_request(&cap_state, &request, &result));
    CHECK_EQ_U64(test, result.rejected.reason, EDITORIAL_REJECTED_FULL);
}

static bool fold_batch(schedule_state *state, const ev_head *head, const schedule_tick_result *result) {
    for (uint32_t index = 0u; index < result->due_count; index++) {
        if (!schedule_fold(state, head, &result->due[index])) return false;
    }
    return true;
}

static void test_batch_limit_emits_16_per_tick_and_requests_now(ctest_t *test) {
    clock_tick tick = {.at_s = 10u};
    ev_head head = {.kind = EDITORIAL_PUB_DUE, .len = EDITORIAL_PUB_DUE_BYTES,
                    .time_us = ((int64_t)SCHED_BENCH_START_UTC + 50) * 1000000};
    schedule_init(&cap_state);
    for (uint32_t index = 1u; index <= 35u; index++) {
        seed_direct_approved(&cap_state, index, 1u);
        seed_direct_scheduled(&cap_state, index, 1u, SCHED_BENCH_START_UTC + 50);
    }
    CHECK(test, schedule_on_tick(&cap_state, &head, &tick, &cap_result));
    CHECK_EQ_U64(test, cap_result.due_count, 16u);
    CHECK(test, cap_result.more_waiting);
    CHECK_EQ_U64(test, cap_result.wake.immediate, 1u);
    CHECK_EQ_U64(test, cap_result.wake.after_s, 1u);
    CHECK(test, fold_batch(&cap_state, &head, &cap_result));
    CHECK(test, schedule_on_tick(&cap_state, &head, &tick, &cap_result));
    CHECK_EQ_U64(test, cap_result.due_count, 16u);
    CHECK(test, fold_batch(&cap_state, &head, &cap_result));
    CHECK(test, schedule_on_tick(&cap_state, &head, &tick, &cap_result));
    CHECK_EQ_U64(test, cap_result.due_count, 3u);
    CHECK(test, !cap_result.more_waiting);
    CHECK_EQ_U64(test, cap_result.wake.active, 0u);
}

static void test_batch_orders_earliest_due_then_post_id(ctest_t *test) {
    clock_tick tick = {.at_s = 1u};
    ev_head head = {.time_us = ((int64_t)SCHED_BENCH_START_UTC + 200) * 1000000};
    uint8_t expected[EDITORIAL_ID_BYTES];
    schedule_init(&cap_state);
    for (uint32_t index = 20u; index >= 1u; index--) {
        seed_direct_approved(&cap_state, index, 1u);
        seed_direct_scheduled(&cap_state, index, 1u, SCHED_BENCH_START_UTC + (int64_t)(index * 5u));
    }
    CHECK(test, schedule_on_tick(&cap_state, &head, &tick, &cap_result));
    CHECK_EQ_U64(test, cap_result.due_count, 16u);
    CHECK(test, cap_result.more_waiting);
    sched_bench_post_id(expected, 1u);
    CHECK_EQ_MEM(test, cap_result.due[0].post_id, 16u, expected, 16u);
    sched_bench_post_id(expected, 16u);
    CHECK_EQ_MEM(test, cap_result.due[15].post_id, 16u, expected, 16u);
}

static void test_missed_batch_caps_at_16_and_sets_more_waiting(ctest_t *test) {
    clock_tick tick = {.at_s = 1u};
    ev_head head = {.time_us = ((int64_t)SCHED_BENCH_START_UTC + 30000) * 1000000};
    schedule_init(&cap_state);
    for (uint32_t index = 1u; index <= 20u; index++) {
        seed_direct_approved(&cap_state, index, 1u);
        seed_direct_scheduled(&cap_state, index, 1u, SCHED_BENCH_START_UTC);
    }
    CHECK(test, schedule_on_tick(&cap_state, &head, &tick, &cap_result));
    CHECK_EQ_U64(test, cap_result.due_count, 0u);
    CHECK_EQ_U64(test, cap_result.missed_count, 16u);
    CHECK(test, cap_result.more_waiting);
    CHECK_EQ_U64(test, cap_result.wake.immediate, 1u);
    for (uint32_t index = 0u; index < cap_result.missed_count; index++) {
        CHECK(test, schedule_mark_missed(&cap_state, &cap_result.missed[index]));
    }
    CHECK(test, schedule_on_tick(&cap_state, &head, &tick, &cap_result));
    CHECK_EQ_U64(test, cap_result.missed_count, 4u);
    CHECK(test, !cap_result.more_waiting);
}

static void test_fired_capacity_accepts_4096_and_tracks_unapplied(ctest_t *test) {
    editorial_pub_due due;
    ev_head head = {.kind = EDITORIAL_PUB_DUE, .len = sizeof due};
    schedule_init(&cap_state);
    memset(&due, 0, sizeof due);
    due.due_utc = SCHED_BENCH_START_UTC;
    due.channel = 1u;
    due.mode = 1u;
    for (uint32_t index = 1u; index <= 4096u; index++) {
        sched_bench_post_id(due.post_id, index);
        due.revision = 1u;
        CHECK(test, publications_key(due.post_id, 1u, 1u, due.pub_id));
        CHECK(test, schedule_fold(&cap_state, &head, &due));
    }
    CHECK_EQ_U64(test, schedule_fired_count(&cap_state), 4096u);
    sched_bench_post_id(due.post_id, 4097u);
    CHECK(test, publications_key(due.post_id, 1u, 1u, due.pub_id));
    CHECK(test, !schedule_fold(&cap_state, &head, &due));
    CHECK_EQ_U64(test, schedule_fired_count(&cap_state), 4096u);
    CHECK_EQ_U64(test, schedule_unapplied_count(&cap_state), 1u);
}

static void test_corrupted_counts_are_clamped_by_selectors(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t out_due = 0;
    schedule_init(&cap_state);
    cap_state.post_count = UINT32_MAX;
    cap_state.fired_count = UINT32_MAX;
    sched_bench_post_id(post_id, 99u);
    CHECK_EQ_U64(test, schedule_fired_count(&cap_state), 4096u);
    CHECK(test, schedule_find(&cap_state, post_id) == NULL);
    CHECK(test, !schedule_due_utc(&cap_state, post_id, &out_due));
    CHECK(test, !schedule_has_fired(&cap_state, post_id));
}

CTEST_SUITE("schedule_capacity",
    {"capacity_accepts_2048_posts_and_refuses_2049th", test_capacity_accepts_2048_posts_and_refuses_2049th},
    {"batch_limit_emits_16_per_tick_and_requests_now", test_batch_limit_emits_16_per_tick_and_requests_now},
    {"batch_orders_earliest_due_then_post_id", test_batch_orders_earliest_due_then_post_id},
    {"missed_batch_caps_at_16_and_sets_more_waiting", test_missed_batch_caps_at_16_and_sets_more_waiting},
    {"fired_capacity_accepts_4096_and_tracks_unapplied", test_fired_capacity_accepts_4096_and_tracks_unapplied},
    {"corrupted_counts_are_clamped_by_selectors", test_corrupted_counts_are_clamped_by_selectors})
