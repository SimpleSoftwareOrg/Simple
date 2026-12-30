#include "ctest/ctest.h"
#include "systems/factory_crew/talk/waits/tests/waits_bench.h"

static void put_run_to_rest(ctest_t *test, uint64_t run, uint64_t about) {
    for (uint64_t key = 1; key <= 4; key++) {
        crew_wait_asked asked = {.run = run, .key = key, .about = about, .warm_s = 300, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&asked));
        waits_bench_pass(270);
        CHECK(test, waits_bench_tick(270));
    }
}

static void check_slots_after_restart(ctest_t *test) {
    const waits_slot *open_slot = waits_find_slot(waits_bench_book(), 1, 10);
    const waits_slot *resting_slot = waits_find_slot(waits_bench_book(), 3, 4);
    evtest_wake_record wake = {0};
    CHECK_EQ_U64(test, waits_bench_wake_count(), 1);
    CHECK(test, waits_bench_wake_at(0, &wake));
    CHECK_EQ_U64(test, wake.after_s, 540);
    CHECK(test, open_slot != NULL);
    CHECK_EQ_U64(test, open_slot->state, WAITS_STATE_OPEN);
    CHECK(test, resting_slot != NULL);
    CHECK_EQ_U64(test, resting_slot->state, WAITS_STATE_RESTING);
}

static void t_after_a_restart_every_wait_is_still_there(ctest_t *test) {
    uint64_t seq = 0;
    crew_wait_asked open_wait = {.run = 1, .key = 10, .about = 200, .warm_s = 600, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked done_wait = {.run = 2, .key = 20, .about = 201, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_open());
    put_run_to_rest(test, 3, 202);
    CHECK(test, waits_bench_ask(&open_wait));
    CHECK(test, waits_bench_ask(&done_wait));
    CHECK(test, waits_bench_answer(201, &seq));
    CHECK(test, waits_bench_restart());
    check_slots_after_restart(test);
    CHECK(test, waits_bench_ask(&done_wait));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_answer(202, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK_EQ_U64(test, waits_resume_count(waits_bench_book()), 1);
    CHECK_EQ_U64(test, waits_resume_at(waits_bench_book(), 0)->run, 3);
    CHECK_EQ_U64(test, waits_resume_at(waits_bench_book(), 0)->result, seq);
    CHECK(test, waits_bench_folds_again());
}

static void tick_three_stills(ctest_t *test, uint64_t run, uint64_t about) {
    crew_wait_over over = {0};
    for (uint64_t key = 1; key <= 3; key++) {
        crew_wait_asked asked = {.run = run, .key = key, .about = about, .warm_s = 300, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&asked));
        waits_bench_pass(270);
        CHECK(test, waits_bench_tick(270));
        CHECK(test, waits_bench_over_at(0, &over));
        CHECK_EQ_U64(test, over.why, CREW_WAIT_STILL);
    }
}

static void t_streak_survives_restart(ctest_t *test) {
    crew_wait_over over = {0};
    crew_wait_asked fourth = {.run = 7, .key = 4, .about = 70, .warm_s = 300, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_open());
    tick_three_stills(test, 7, 70);
    CHECK(test, waits_bench_restart());
    CHECK(test, waits_bench_ask(&fourth));
    CHECK_EQ_U64(test, waits_find_slot(waits_bench_book(), 7, 4)->stills, 3);
    waits_bench_pass(270);
    CHECK(test, waits_bench_tick(270));
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.why, CREW_WAIT_REST);
    CHECK(test, waits_bench_folds_again());
}

CTEST_SUITE("waits_restart",
            {"after_a_restart_every_wait_is_still_there", t_after_a_restart_every_wait_is_still_there},
            {"streak_survives_restart", t_streak_survives_restart})
