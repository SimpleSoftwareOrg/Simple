#include "ctest/ctest.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/sim/queuesim/queuesim.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/system/outside_system.h"
#include "systems/outside/system/tests/outside_bench.h"
#include "systems/outside/viva/catalog/viva_catalog.h"

static outside_bench bench;

static const queuesim_place places[] = {
    {.plan = &bench.plan, .system = &outside_system, .number = OUTSIDE_BENCH_OUTSIDE, .services = 1,
     .tick = ICASH_CLOCK_TICK, .want = ICASH_OUTCALL_WANT, .go = ICASH_OUTCALL_GO, .done = ICASH_OUTCALL_DONE},
    {.plan = &bench.plan, .system = &outside_system, .number = OUTSIDE_BENCH_OUTSIDE, .services = 1,
     .tick = D1_CLOCK_TICK, .want = D1_OUTCALL_WANT, .go = D1_OUTCALL_GO, .done = D1_OUTCALL_DONE},
    {.plan = &bench.plan, .system = &outside_system, .number = OUTSIDE_BENCH_OUTSIDE, .services = 1,
     .tick = VIVA_CLOCK_TICK, .want = VIVA_OUTCALL_WANT, .go = VIVA_OUTCALL_GO, .done = VIVA_OUTCALL_DONE},
};

static void check_place(ctest_t *test, const queuesim_place *place) {
    queuesim_result result;
    CHECK(test, queuesim_run(place, &result));
    CHECK_EQ_U64(test, result.waiting, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.first_gos, 1);
    CHECK_EQ_U64(test, result.most_gos, 1);
    CHECK(test, result.same_after_replay);
    CHECK_EQ_U64(test, result.kept, OUTCALL_QUEUE_SLOTS - 1);
    CHECK_EQ_U64(test, result.went_once, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.ended_once, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.out_of_order, 0);
    CHECK(test, result.others > 0);
    CHECK_EQ_U64(test, result.left, 0);
}

static void t_a_full_queue_of_each_source_goes_in_order_over_a_restart(ctest_t *test) {
    outside_bench_describe(&bench);
    CHECK_EQ_U64(test, outside_bench_build(&bench, EVWIRE_STRICT), EVPLAN_OK);
    for (uint32_t index = 0; index < sizeof places / sizeof places[0]; index++) check_place(test, &places[index]);
}

CTEST_SUITE("outside_line",
            {"a_full_queue_of_each_source_goes_in_order_over_a_restart",
            t_a_full_queue_of_each_source_goes_in_order_over_a_restart})
