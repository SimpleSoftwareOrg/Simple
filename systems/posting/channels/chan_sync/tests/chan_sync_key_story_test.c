#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { CHANNELS = 2, POSTS = 12, ACTS = 80, END_TICKS = 30, END_TICK_S = 59, ACT_TICK_S = 25, STATUS_OK = 200 };
enum { ACT_TICK = 5, ACT_ANSWER = 8, ACT_STORE = 10, ACT_QUEUE = 12, ACT_RESTART = 13 };

typedef enum story_plant { PLANT_NOTHING = 0, PLANT_DOUBLE = 1, PLANT_LOSS = 2 } story_plant;

typedef struct story {
    uint64_t random;
    uint32_t queued;
    uint32_t starts;
    uint32_t waits;
    story_plant plant;
    uint8_t store;
    uint8_t online[POSTS + 1];
    uint8_t told[POSTS + 1];
} story;

static uint32_t story_roll(story *now, uint32_t sides) {
    now->random = now->random * 6364136223846793005u + 1442695040888963407u;
    return (uint32_t)(now->random >> 33u) % sides;
}

static uint32_t story_number_of(const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    uint8_t wanted[CHANNELS_ID_BYTES];
    for (uint32_t post = 1; post <= POSTS; post++) {
        bench_make_id(wanted, post);
        if (memcmp(wanted, pub_id, sizeof wanted) == 0) return post;
    }
    return 0;
}

static void story_reads_ends(story *now) {
    channels_ended ended;
    for (uint32_t index = 0; bench_find_output(CHANNELS_ENDED, index, &ended, sizeof ended); index++) {
        if (ended.result == CHANNELS_RESULT_UNKNOWN) now->told[story_number_of(ended.pub_id)] = 1;
    }
}

static uint8_t story_outcome(story *now, uint32_t post) {
    const story_plant plant = now->plant;
    if (now->store == CHANNELS_STORE_LOCKED) return OUTCALL_OUTCOME_KEY_LOCKED;
    if (now->store != CHANNELS_STORE_OPEN) return OUTCALL_OUTCOME_KEY_AWAY;
    now->plant = PLANT_NOTHING;
    if (plant != PLANT_LOSS) now->online[post] += 1;
    return plant == PLANT_DOUBLE ? OUTCALL_OUTCOME_KEY_LOCKED : OUTCALL_OUTCOME_OK;
}

static void story_answers(ctest_t *test, story *now, uint8_t channel) {
    const chan_sync_item *item = chan_sync_in_flight(chan_sync_bench_book(), channel);
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_NOT_SENT};
    outcall_done done;
    if (item == NULL) return;
    done = bench_make_done(item->call, channel, item->operation, story_outcome(now, story_number_of(item->pub_id)));
    if (done.outcome == OUTCALL_OUTCOME_OK) {
        arg.flags = CHANNELS_DONE_FLAG_EXCHANGED;
        done.http_status = STATUS_OK;
    } else {
        now->waits += 1;
    }
    CHECK(test, bench_leaves(channel));
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    story_reads_ends(now);
}

static void story_store_turns(ctest_t *test, story *now) {
    now->store = (uint8_t)(CHANNELS_STORE_OPEN + story_roll(now, 3));
    if (story_roll(now, 4) != 0) CHECK(test, bench_store_seen(now->store));
}

static void story_queues(ctest_t *test, story *now) {
    if (now->queued == POSTS) return;
    now->queued += 1;
    CHECK(test, bench_queue_pub(now->queued, (uint8_t)(1 + now->queued % CHANNELS), EDITORIAL_MODE_API));
}

static void story_restarts(ctest_t *test, story *now) {
    for (uint8_t channel = 1; channel <= CHANNELS; channel++) {
        const chan_sync_item *item = chan_sync_in_flight(chan_sync_bench_book(), channel);
        if (item == NULL || story_roll(now, 2) == 0) continue;
        if (now->store == CHANNELS_STORE_OPEN && story_roll(now, 2) == 0) now->online[story_number_of(item->pub_id)] += 1;
        CHECK(test, bench_leaves(channel));
    }
    now->starts += 1;
    CHECK(test, chan_sync_bench_start(now->starts));
    story_reads_ends(now);
}

static void story_acts(ctest_t *test, story *now) {
    const uint32_t act = story_roll(now, ACT_RESTART);
    if (act < ACT_TICK) CHECK(test, bench_tick_or_idle(story_roll(now, ACT_TICK_S)));
    else if (act < ACT_ANSWER) story_answers(test, now, (uint8_t)(1 + story_roll(now, CHANNELS)));
    else if (act < ACT_STORE) story_store_turns(test, now);
    else if (act < ACT_QUEUE) story_queues(test, now);
    else story_restarts(test, now);
}

static void story_opens(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    for (uint8_t channel = 1; channel <= CHANNELS; channel++) {
        CHECK(test, bench_set_gap(channel, 0));
        CHECK(test, bench_set_switch(channel, 1));
    }
}

static void story_ends(ctest_t *test, story *now) {
    while (now->queued < POSTS) story_queues(test, now);
    now->store = CHANNELS_STORE_OPEN;
    CHECK(test, bench_store_seen(now->store));
    for (uint32_t tick = 0; tick < END_TICKS; tick++) {
        for (uint8_t channel = 1; channel <= CHANNELS; channel++) story_answers(test, now, channel);
        CHECK(test, bench_tick_or_idle(END_TICK_S));
    }
}

static uint32_t story_faults(const story *now) {
    uint32_t faults = 0;
    for (uint32_t post = 1; post <= POSTS; post++) {
        const bool is_double = now->online[post] > 1;
        const bool is_lost = now->online[post] == 0 && now->told[post] == 0;
        if (is_double || is_lost) faults += 1;
    }
    return faults;
}

static uint32_t story_told(ctest_t *test, uint32_t seed, story_plant plant, uint32_t *waits) {
    story now = {.random = seed * 7919u + 1u, .starts = 1, .plant = plant, .store = CHANNELS_STORE_OPEN};
    story_opens(test);
    for (uint32_t act = 0; act < ACTS; act++) story_acts(test, &now);
    story_ends(test, &now);
    for (uint8_t channel = 1; channel <= CHANNELS; channel++) CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), channel).total, 0);
    CHECK(test, chan_sync_bench_refold());
    *waits += now.waits;
    return story_faults(&now);
}

static void story_runs(ctest_t *test, uint32_t seed, bool must_wait) {
    uint32_t waits = 0;
    CHECK_EQ_U64(test, story_told(test, seed, PLANT_NOTHING, &waits), 0);
    CHECK(test, waits > 0 || !must_wait);
}

static void t_no_post_is_doubled_or_lost_in_story_1(ctest_t *test) { story_runs(test, 1, true); }

static void t_no_post_is_doubled_or_lost_in_story_2(ctest_t *test) { story_runs(test, 2, true); }

static void t_no_post_is_doubled_or_lost_in_story_3(ctest_t *test) { story_runs(test, 3, true); }

static void t_no_post_is_doubled_or_lost_in_story_101(ctest_t *test) { story_runs(test, 101, true); }

static void t_no_post_is_doubled_or_lost_in_story_102(ctest_t *test) { story_runs(test, 102, false); }

static void t_no_post_is_doubled_or_lost_in_story_103(ctest_t *test) { story_runs(test, 103, false); }

static void t_no_post_is_doubled_or_lost_in_story_201(ctest_t *test) { story_runs(test, 201, false); }

static void t_no_post_is_doubled_or_lost_in_story_202(ctest_t *test) { story_runs(test, 202, false); }

static void t_no_post_is_doubled_or_lost_in_story_203(ctest_t *test) { story_runs(test, 203, true); }

static void t_no_post_is_doubled_or_lost_in_story_301(ctest_t *test) { story_runs(test, 301, true); }

static void t_no_post_is_doubled_or_lost_in_story_302(ctest_t *test) { story_runs(test, 302, false); }

static void t_no_post_is_doubled_or_lost_in_story_303(ctest_t *test) { story_runs(test, 303, true); }

static void t_a_planted_double_and_a_planted_loss_are_found(ctest_t *test) {
    uint32_t waits = 0;
    CHECK_EQ_U64(test, story_told(test, 1, PLANT_DOUBLE, &waits), 1);
    CHECK_EQ_U64(test, story_told(test, 1, PLANT_LOSS, &waits), 1);
}

CTEST_SUITE("chan_sync_key_story",
            {"no_post_is_doubled_or_lost_in_story_1", t_no_post_is_doubled_or_lost_in_story_1},
            {"no_post_is_doubled_or_lost_in_story_2", t_no_post_is_doubled_or_lost_in_story_2},
            {"no_post_is_doubled_or_lost_in_story_3", t_no_post_is_doubled_or_lost_in_story_3},
            {"no_post_is_doubled_or_lost_in_story_101", t_no_post_is_doubled_or_lost_in_story_101},
            {"no_post_is_doubled_or_lost_in_story_102", t_no_post_is_doubled_or_lost_in_story_102},
            {"no_post_is_doubled_or_lost_in_story_103", t_no_post_is_doubled_or_lost_in_story_103},
            {"no_post_is_doubled_or_lost_in_story_201", t_no_post_is_doubled_or_lost_in_story_201},
            {"no_post_is_doubled_or_lost_in_story_202", t_no_post_is_doubled_or_lost_in_story_202},
            {"no_post_is_doubled_or_lost_in_story_203", t_no_post_is_doubled_or_lost_in_story_203},
            {"no_post_is_doubled_or_lost_in_story_301", t_no_post_is_doubled_or_lost_in_story_301},
            {"no_post_is_doubled_or_lost_in_story_302", t_no_post_is_doubled_or_lost_in_story_302},
            {"no_post_is_doubled_or_lost_in_story_303", t_no_post_is_doubled_or_lost_in_story_303},
            {"a_planted_double_and_a_planted_loss_are_found", t_a_planted_double_and_a_planted_loss_are_found})
