#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/tests/acts_asker.h"
#include "lib/mod/acts/tests/acts_bench.h"

enum { ANNA = ACTS_BENCH_ANNA, BEN = ACTS_BENCH_BEN, PLACES = 16, HOWS = 6 };
enum { KEYS, MONEY, MACHINES, ASKERS };

typedef struct story {
    uint32_t place;
    uint32_t crash;
    uint32_t done;
    uint32_t closed;
    uint32_t heard[HOWS];
    uint32_t accepted;
    uint32_t refused;
    bool holds;
} story;

static acts_waiting before;
static acts_asker askers[ASKERS];

static void listen(story *told) {
    for (uint32_t index = 0; index < ASKERS; index++) acts_asker_hears(&askers[index]);
    told->accepted += acts_bench_count(ACTS_BENCH_ACCEPTED);
    told->refused += acts_bench_count(ACTS_BENCH_NOT_COUNTED);
    for (uint32_t index = 0; index < evtest_output_count(&acts_bench_kit()->bench); index++) {
        const unsigned char *payload = NULL;
        acts_ended ended;
        ev_head head;
        if (!evtest_output(&acts_bench_kit()->bench, index, &head, &payload) || head.kind != ACTS_BENCH_ENDED) continue;
        memcpy(&ended, payload, sizeof ended);
        told->heard[ended.how]++;
    }
}

static void perhaps_crash(story *told, int64_t now_us) {
    if (told->place++ != told->crash) return;
    before = *acts_bench_waiting();
    told->holds = told->holds && evtest_kit_start(acts_bench_kit(), 2, now_us) == EVTEST_OK &&
                  acts_bench_count(ACTS_BENCH_ENDED) == 0u &&
                  acts_bench_count(ACTS_BENCH_ACCEPTED) == 0u && acts_bench_count(ACTS_BENCH_NOT_COUNTED) == 0u &&
                  memcmp(&before, acts_bench_waiting(), sizeof before) == 0;
}

static void do_what_is_agreed(story *told, int64_t now_us) {
    for (uint32_t index = 0; index < ASKERS; index++) (void)acts_asker_ticks(&askers[index], now_us);
    told->done = askers[KEYS].done + askers[MONEY].done + askers[MACHINES].done;
    told->closed = askers[KEYS].closed + askers[MONEY].closed + askers[MACHINES].closed;
}

static void after(story *told, bool stepped, int64_t now_us) {
    told->holds = told->holds && stepped;
    listen(told);
    perhaps_crash(told, now_us);
    do_what_is_agreed(told, now_us);
    perhaps_crash(told, now_us);
}

static story tell(uint32_t crash) {
    acts_asked first = acts_bench_question(ACTS_KEY, ACTS_PART_KEYS, 1);
    acts_asked other = acts_bench_question(ACTS_MONEY_LIMIT, ACTS_PART_MONEY, 1);
    acts_asked third = acts_bench_question(ACTS_MACHINE_OUT, ACTS_PART_APPLICATION, 1);
    story told = {.crash = crash, .holds = acts_bench_open_with_people()};
    int64_t week_us = acts_bench_t0 + acts_bench_week_us;
    uint64_t act;
    acts_agreed yes;
    memset(askers, 0, sizeof askers);
    act = acts_asker_ask(&askers[KEYS], &first, acts_bench_t0);
    yes = acts_bench_yes(act, ANNA);
    after(&told, act != 0u, acts_bench_t0);
    after(&told, acts_asker_ask(&askers[MONEY], &other, acts_bench_t0) != 0u, acts_bench_t0);
    after(&told, acts_bench_agree_with(&yes, acts_bench_t0), acts_bench_t0);
    after(&told, acts_bench_agree_with(&yes, acts_bench_t0 + 1), acts_bench_t0 + 1);
    act = acts_asker_ask(&askers[MACHINES], &third, acts_bench_t0 + 1);
    after(&told, act != 0u, acts_bench_t0 + 1);
    after(&told, acts_bench_agree(act, BEN, acts_bench_t0 + 1), acts_bench_t0 + 1);
    after(&told, acts_bench_tick(week_us - 1), week_us - 1);
    after(&told, acts_bench_tick(week_us), week_us);
    return told;
}

static void t_a_restart_at_every_event_does_nothing_twice_and_loses_nothing(ctest_t *test) {
    for (uint32_t crash = 0; crash <= PLACES; crash++) {
        story told = tell(crash);
        CHECK(test, told.holds);
        CHECK_EQ_U64(test, told.place, PLACES);
        CHECK_EQ_U64(test, told.done, 1);
        CHECK_EQ_U64(test, told.closed, 2);
        CHECK_EQ_U64(test, told.accepted, 1);
        CHECK_EQ_U64(test, told.refused, 2);
        CHECK_EQ_U64(test, told.heard[ACTS_LATE], 2);
        CHECK_EQ_U64(test, told.heard[ACTS_REFUSED], 0);
        CHECK_EQ_U64(test, acts_bench_waiting()->count, 0);
    }
}

CTEST_SUITE("acts_restart", {"a_restart_at_every_event_does_nothing_twice_and_loses_nothing",
                             t_a_restart_at_every_event_does_nothing_twice_and_loses_nothing})
