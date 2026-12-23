#include "ctest/ctest.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/sim/queuesim/queuesim.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static inbox_bench bench;
static evwire_report report;

static const queuesim_place place = {
    .plan = &bench.plan, .system = &inbox_system, .number = 0, .services = SOURCES_SERVICE_INSTAGRAM_SEND,
    .tick = SOURCES_CLOCK_TICK, .want = SOURCES_OUTCALL_WANT, .go = SOURCES_OUTCALL_GO, .done = SOURCES_OUTCALL_DONE};

static void t_a_full_queue_of_six_services_goes_in_order_over_a_restart(ctest_t *test) {
    queuesim_result result;
    CHECK(test, inbox_bench_open(&bench, EVWIRE_STRICT, &report));
    CHECK(test, place.services > OUTCALL_QUEUE_TICK_GOS);
    CHECK(test, queuesim_run(&place, &result));
    CHECK_EQ_U64(test, result.waiting, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.first_gos, OUTCALL_QUEUE_TICK_GOS);
    CHECK_EQ_U64(test, result.most_gos, OUTCALL_QUEUE_TICK_GOS);
    CHECK(test, result.same_after_replay);
    CHECK_EQ_U64(test, result.kept, OUTCALL_QUEUE_SLOTS - OUTCALL_QUEUE_TICK_GOS);
    CHECK_EQ_U64(test, result.went_once, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.ended_once, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.out_of_order, 0);
    CHECK_EQ_U64(test, result.others, 0);
    CHECK_EQ_U64(test, result.left, 0);
}

CTEST_SUITE("inbox_line",
            {"a_full_queue_of_six_services_goes_in_order_over_a_restart",
            t_a_full_queue_of_six_services_goes_in_order_over_a_restart})
