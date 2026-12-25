#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/tests/schedule_bench.h"

enum {
    AGAIN_POSTS = 6,
    AGAIN_STEPS = 260,
    AGAIN_SEEDS = 200,
    AGAIN_CHANNEL = 3,
    AGAIN_LONGEST_WAIT_S = 90,
    AGAIN_ACTIONS = 9
};

typedef enum again_stand { AGAIN_PLANNED, AGAIN_HANDED_OVER, AGAIN_SENT, AGAIN_MISSED } again_stand;

typedef struct again_story {
    int64_t due_utc;
    again_stand stand;
    uint8_t reserved[4];
} again_story;

typedef struct again_seen {
    uint32_t second_hand_overs;
    uint32_t kept_after_a_hand_over;
    uint32_t online_after_a_miss;
} again_seen;

static schedule_tick_result again_result;
static schedule_state again_copy;
static again_story again_stories[AGAIN_POSTS + 1];
static again_seen again_counts;
static uint64_t again_random;

static uint32_t again_below(uint32_t limit) {
    again_random ^= again_random << 13;
    again_random ^= again_random >> 7;
    again_random ^= again_random << 17;
    return (uint32_t)(again_random % limit);
}

static void again_plan(ctest_t *test, uint32_t number, int64_t due_utc) {
    CHECK(test, sched_bench_schedule(number, 1u, AGAIN_CHANNEL, due_utc));
    again_stories[number].due_utc = due_utc;
    again_stories[number].stand = AGAIN_PLANNED;
}

static void again_open(ctest_t *test, uint32_t posts) {
    memset(again_stories, 0, sizeof again_stories);
    CHECK(test, sched_bench_open());
    for (uint32_t number = 1; number <= posts; number++) {
        CHECK(test, sched_bench_approve(number, 1u, 7u));
        again_plan(test, number, sched_bench_now_utc() + 10);
    }
}

static uint32_t again_number_of(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint8_t wanted[EDITORIAL_ID_BYTES];
    for (uint32_t number = 1; number <= AGAIN_POSTS; number++) {
        sched_bench_post_id(wanted, number);
        if (memcmp(wanted, post_id, sizeof wanted) == 0) return number;
    }
    return 0;
}

static void again_take_due(ctest_t *test, const editorial_pub_due *due) {
    again_story *story = &again_stories[again_number_of(due->post_id)];
    CHECK_EQ_I64(test, story->stand, AGAIN_PLANNED);
    CHECK_EQ_I64(test, due->due_utc, story->due_utc);
    if (schedule_has_fired(sched_bench_state(), due->pub_id)) again_counts.second_hand_overs += 1u;
    story->stand = AGAIN_HANDED_OVER;
    CHECK(test, sched_bench_fold_pub_due(due));
}

static void again_tell_missed(ctest_t *test, uint32_t number) {
    editorial_post_missed event = {.due_utc = again_stories[number].due_utc, .revision = 1u, .channel = AGAIN_CHANNEL};
    sched_bench_post_id(event.post_id, number);
    again_stories[number].stand = AGAIN_MISSED;
    CHECK(test, sched_bench_record_event(EDITORIAL_POST_MISSED, &event, sizeof event, sched_bench_now_utc() * 1000000));
}

static void again_tick(ctest_t *test, uint32_t advance_s) {
    clock_tick tick;
    ev_head head;
    sched_bench_advance_s(advance_s);
    head = sched_bench_tick_head(advance_s, &tick);
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &again_result));
    for (uint32_t index = 0; index < again_result.due_count; index++) again_take_due(test, &again_result.due[index]);
    for (uint32_t index = 0; index < again_result.missed_count; index++) {
        const uint32_t number = again_number_of(again_result.missed[index].post_id);
        CHECK_EQ_I64(test, again_stories[number].stand, AGAIN_PLANNED);
        again_tell_missed(test, number);
    }
}

static void again_check_none_forgotten(ctest_t *test) {
    const int64_t now_utc = sched_bench_now_utc();
    for (uint32_t number = 1; number <= AGAIN_POSTS; number++) {
        CHECK(test, again_stories[number].stand != AGAIN_PLANNED || again_stories[number].due_utc > now_utc);
    }
}

static void again_mode(ctest_t *test, uint8_t mode) {
    CHECK(test, sched_bench_channel_set(AGAIN_CHANNEL, mode, 1u));
}

static void again_note_kept(void) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    for (uint32_t slot = 0; slot < sched_bench_state()->post_count; slot++) {
        const schedule_entry *entry = &sched_bench_state()->entries[slot];
        if (entry->fired != SCHEDULE_KEPT_BACK || !publications_key(entry->post_id, 1u, AGAIN_CHANNEL, pub_id)) continue;
        if (schedule_has_fired(sched_bench_state(), pub_id)) again_counts.kept_after_a_hand_over += 1u;
    }
}

static bool again_may_plan(uint32_t number, int64_t due_utc) {
    schedule_req request = {.fact = {.due_utc = due_utc, .revision = 1u, .channel = AGAIN_CHANNEL}, .actor = EDITORIAL_ORIGIN_PERSON};
    schedule_result result;
    sched_bench_post_id(request.fact.post_id, number);
    return schedule_request(sched_bench_state(), &request, &result);
}

static void again_person_plans(ctest_t *test, uint32_t number) {
    const int64_t due_utc = sched_bench_now_utc() + again_below(AGAIN_LONGEST_WAIT_S);
    const again_stand stand = again_stories[number].stand;
    const bool is_free = stand == AGAIN_PLANNED || stand == AGAIN_MISSED;
    CHECK(test, again_may_plan(number, due_utc) == is_free);
    if (is_free) again_plan(test, number, due_utc);
}

static void again_end_hand_over(ctest_t *test, uint32_t number, bool has_left) {
    if (again_stories[number].stand != AGAIN_HANDED_OVER) return;
    if (has_left) again_stories[number].stand = AGAIN_SENT;
    else again_tell_missed(test, number);
}

static void again_person_posts(ctest_t *test, uint32_t number) {
    editorial_pub_live event = {.live_utc = sched_bench_now_utc(), .person = 7u, .channel = AGAIN_CHANNEL, .actor = EDITORIAL_PUB_ACTOR_PERSON};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    sched_bench_post_id(post_id, number);
    CHECK(test, publications_key(post_id, 1u, AGAIN_CHANNEL, event.pub_id));
    if (again_stories[number].stand == AGAIN_MISSED) again_counts.online_after_a_miss += 1u;
    again_stories[number].stand = AGAIN_SENT;
    CHECK(test, sched_bench_record_event(EDITORIAL_PUB_LIVE, &event, sizeof event, sched_bench_now_utc() * 1000000));
}

static void again_restart(ctest_t *test) {
    schedule_init(&again_copy);
    CHECK(test, sched_bench_log_replay(&again_copy));
    CHECK_EQ_U64(test, schedule_scheduled_count(&again_copy), schedule_scheduled_count(sched_bench_state()));
    CHECK_EQ_MEM(test, again_copy.entries, sizeof again_copy.entries, sched_bench_state()->entries, sizeof again_copy.entries);
}

static void again_act(ctest_t *test, uint32_t action, uint32_t number) {
    if (action == 0) {
        again_tick(test, again_below(AGAIN_LONGEST_WAIT_S));
        again_check_none_forgotten(test);
    } else if (action == 1u) {
        sched_bench_advance_s(again_below(AGAIN_LONGEST_WAIT_S));
    } else if (action == 2u) {
        again_mode(test, EDITORIAL_MODE_MANUAL);
    } else if (action == 3u) {
        again_mode(test, EDITORIAL_MODE_API);
        again_note_kept();
    } else if (action == 4u) {
        again_end_hand_over(test, number, again_below(8u) == 0);
    } else if (action == 5u) {
        if (again_stories[number].stand == AGAIN_MISSED && again_below(3u) == 0) again_person_posts(test, number);
    } else {
        again_person_plans(test, number);
    }
}

static void t_kept_back_after_a_hand_over_and_planned_again_goes_out(ctest_t *test) {
    again_open(test, 1u);
    again_tick(test, 10u);
    CHECK_EQ_U64(test, again_result.due_count, 1u);
    again_tell_missed(test, 1u);
    again_plan(test, 1u, sched_bench_now_utc() + 10);
    again_mode(test, EDITORIAL_MODE_MANUAL);
    sched_bench_advance_s(20u);
    again_mode(test, EDITORIAL_MODE_API);
    again_plan(test, 1u, sched_bench_now_utc() + 10);
    CHECK_EQ_U64(test, schedule_scheduled_count(sched_bench_state()), 1u);
    again_tick(test, 10u);
    CHECK_EQ_U64(test, again_result.due_count, 1u);
    again_tick(test, 10u);
    CHECK_EQ_U64(test, again_result.due_count + again_result.missed_count, 0u);
}

static void again_put_online(ctest_t *test, uint32_t number) {
    again_person_posts(test, number);
    CHECK(test, !again_may_plan(number, sched_bench_now_utc() + 10));
    again_restart(test);
    again_tick(test, 10u);
}

static void t_online_by_hand_it_never_goes_out_again(ctest_t *test) {
    for (uint32_t round = 0; round < 2u; round++) {
        again_open(test, 2u);
        sched_bench_advance_s(20u);
        if (round != 0) again_tell_missed(test, 1u);
        again_put_online(test, 1u);
        CHECK_EQ_U64(test, again_result.due_count, 1u);
        CHECK_EQ_U64(test, again_result.missed_count, 0u);
    }
}

static void t_online_by_hand_after_it_was_kept_back(ctest_t *test) {
    again_open(test, 2u);
    again_mode(test, EDITORIAL_MODE_MANUAL);
    sched_bench_advance_s(20u);
    again_mode(test, EDITORIAL_MODE_API);
    again_put_online(test, 1u);
    CHECK_EQ_U64(test, again_result.due_count, 0u);
    CHECK_EQ_U64(test, again_result.missed_count, 1u);
    CHECK_EQ_U64(test, again_number_of(again_result.missed[0].post_id), 2u);
}

static void t_in_any_order_none_is_sent_twice_or_forgotten(ctest_t *test) {
    memset(&again_counts, 0, sizeof again_counts);
    for (uint32_t seed = 1; seed <= AGAIN_SEEDS; seed++) {
        again_random = 0x9E3779B97F4A7C15ULL * seed;
        again_open(test, AGAIN_POSTS);
        for (uint32_t step = 0; step < AGAIN_STEPS; step++) again_act(test, again_below(AGAIN_ACTIONS), again_below(AGAIN_POSTS) + 1u);
        again_restart(test);
        again_tick(test, AGAIN_LONGEST_WAIT_S);
        again_check_none_forgotten(test);
    }
    CHECK(test, again_counts.second_hand_overs > 100u);
    CHECK(test, again_counts.kept_after_a_hand_over > 100u);
    CHECK(test, again_counts.online_after_a_miss > 100u);
}

CTEST_SUITE("schedule_again",
            {"kept_back_after_a_hand_over_and_planned_again_goes_out", t_kept_back_after_a_hand_over_and_planned_again_goes_out},
            {"online_by_hand_after_it_was_kept_back", t_online_by_hand_after_it_was_kept_back},
            {"online_by_hand_it_never_goes_out_again", t_online_by_hand_it_never_goes_out_again},
            {"in_any_order_none_is_sent_twice_or_forgotten", t_in_any_order_none_is_sent_twice_or_forgotten})
