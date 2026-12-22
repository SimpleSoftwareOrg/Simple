#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_pull/tests/pull_bench.h"

static void t_each_of_the_seven_endings_frees_asking(ctest_t *test) {
    static const uint16_t kinds[] = {RUN_PROC_EXITED, RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN,
                                     RUN_PROC_START_REFUSED, RUN_REFUSED, RUN_LOST};
    static const uint32_t waits[] = {60u, 120u, 240u, 300u, 300u, 300u, 300u};
    uint64_t step;
    CHECK(test, pull_bench_open());
    CHECK_EQ_I64(test, pull_bench_published(1000u, 42u, 77u), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(29u, 30u), EVTEST_OK);
    for (uint32_t index = 0; index < 7u; index++) {
        step = pull_bench_asking_step();
        CHECK(test, step != 0u);
        CHECK_EQ_I64(test, pull_bench_end(kinds[index], step), EVTEST_OK);
        CHECK_EQ_U64(test, pull_bench_slot(1000u)->asking, 0u);
        CHECK_EQ_U64(test, pull_bench_slot(1000u)->misses, index + 1u);
        CHECK_EQ_U64(test, pull_bench_slot(1000u)->left_s, waits[index]);
        if (index == 6u) break;
        CHECK_EQ_I64(test, pull_bench_tick(waits[index] - 1u, 100u), EVTEST_OK);
        CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 1u);
        CHECK_EQ_U64(test, pull_bench_slot(1000u)->asking, 1u);
    }
}

static void t_a_restart_asks_again_within_one_second(ctest_t *test) {
    uint64_t first;
    uint64_t second;
    CHECK(test, pull_bench_open());
    CHECK_EQ_I64(test, pull_bench_published(1000u, 42u, 77u), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(29u, 30u), EVTEST_OK);
    first = pull_bench_asking_step();
    CHECK(test, first != 0u);
    CHECK_EQ_I64(test, pull_bench_restart(), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->asking, 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->left_s, 1u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->misses, 0u);
    CHECK_EQ_I64(test, pull_bench_tick(0u, 100u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 1u);
    second = pull_bench_asking_step();
    CHECK(test, second != 0u && second != first);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->asking, 1u);
}

static void t_nine_pulls_evict_slot_zero(ctest_t *test) {
    const run_pull_table *table;
    CHECK(test, pull_bench_open());
    for (uint32_t pull = 1u; pull <= 8u; pull++) {
        CHECK_EQ_I64(test, pull_bench_published(1000u + pull, pull, pull), EVTEST_OK);
    }
    table = pull_bench_table();
    CHECK_EQ_U64(test, table->claims, 8u);
    CHECK_EQ_U64(test, table->evicted, 0u);
    CHECK_EQ_U64(test, table->slots[0].run_id, 1001u);
    CHECK_EQ_I64(test, pull_bench_published(1009u, 9u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, table->claims, 9u);
    CHECK_EQ_U64(test, table->evicted, 1u);
    CHECK_EQ_U64(test, table->slots[0].run_id, 1009u);
    CHECK_EQ_U64(test, table->slots[0].pull, 9u);
    CHECK_EQ_U64(test, table->slots[1].run_id, 1002u);
    CHECK_EQ_U64(test, table->slots[7].run_id, 1008u);
}

static void t_resting_slots_are_reused_before_slot_zero(ctest_t *test) {
    const run_pull_table *table = pull_bench_table();
    CHECK(test, pull_bench_open());
    for (uint32_t pull = 1u; pull <= 8u; pull++) {
        CHECK_EQ_I64(test, pull_bench_published(1000u + pull, pull, pull), EVTEST_OK);
    }
    CHECK_EQ_I64(test, pull_bench_seen(1004u, 4u, PULL_MERGED), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_seen(1006u, 6u, PULL_CLOSED), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_published(1009u, 9u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, table->slots[3].run_id, 1009u);
    CHECK_EQ_U64(test, table->evicted, 0u);
    CHECK_EQ_I64(test, pull_bench_published(1010u, 10u, 10u), EVTEST_OK);
    CHECK_EQ_U64(test, table->slots[5].run_id, 1010u);
    CHECK_EQ_U64(test, table->evicted, 0u);
    CHECK_EQ_I64(test, pull_bench_published(1011u, 11u, 11u), EVTEST_OK);
    CHECK_EQ_U64(test, table->slots[0].run_id, 1011u);
    CHECK_EQ_U64(test, table->evicted, 1u);
}

static void t_an_expired_slot_is_reused_before_slot_zero(ctest_t *test) {
    const run_pull_table *table = pull_bench_table();
    CHECK(test, pull_bench_open());
    for (uint32_t pull = 1u; pull <= 8u; pull++) {
        CHECK_EQ_I64(test, pull_bench_published(1000u + pull, pull, pull), EVTEST_OK);
    }
    CHECK_EQ_I64(test, pull_bench_tick(UINT32_MAX, 86400u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, table->slots[0].life_s, 0u);
    CHECK_EQ_I64(test, pull_bench_published(1009u, 9u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, table->slots[0].run_id, 1009u);
    CHECK_EQ_U64(test, table->evicted, 0u);
    CHECK_EQ_U64(test, table->claims, 9u);
}

static void t_the_same_step_twice_is_not_refused_and_gives_two_answers(ctest_t *test) {
    run_pull_seen pending = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 4u, .failed = 0u, .pending = 1u,
                             .state = PULL_OPEN};
    run_pull_seen settled = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 4u, .failed = 1u, .pending = 0u,
                             .state = PULL_OPEN};
    uint64_t first;
    uint64_t second;
    CHECK(test, pull_bench_open());
    CHECK_EQ_I64(test, pull_bench_published(1000u, 42u, 77u), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(29u, 30u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 1u);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_REFUSED), 0u);
    first = pull_bench_asking_step();
    CHECK_EQ_I64(test, pull_bench_output(first, "OPEN 5 4 1\n"), EVTEST_OK);
    CHECK(test, pull_bench_has(RUN_PULL_SEEN, &pending, sizeof pending));
    CHECK_EQ_I64(test, pull_bench_exit(first, 0, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(59u, 100u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 1u);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_REFUSED), 0u);
    second = pull_bench_asking_step();
    CHECK(test, second != 0u && second != first);
    CHECK_EQ_I64(test, pull_bench_output(second, "OPEN 5 4 0\n"), EVTEST_OK);
    CHECK(test, pull_bench_has(RUN_PULL_SEEN, &settled, sizeof settled));
    CHECK_EQ_I64(test, pull_bench_exit(second, 0, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_runs()->refused, 0u);
    CHECK(test, run_keep_find(pull_bench_runs(), first) != NULL);
    CHECK(test, run_keep_find(pull_bench_runs(), second) != NULL);
}

CTEST_SUITE("run_pull_end",
            {"each_of_the_seven_endings_frees_asking", t_each_of_the_seven_endings_frees_asking},
            {"a_restart_asks_again_within_one_second", t_a_restart_asks_again_within_one_second},
            {"nine_pulls_evict_slot_zero", t_nine_pulls_evict_slot_zero},
            {"resting_slots_are_reused_before_slot_zero", t_resting_slots_are_reused_before_slot_zero},
            {"an_expired_slot_is_reused_before_slot_zero", t_an_expired_slot_is_reused_before_slot_zero},
            {"the_same_step_twice_is_not_refused_and_gives_two_answers",
             t_the_same_step_twice_is_not_refused_and_gives_two_answers})
