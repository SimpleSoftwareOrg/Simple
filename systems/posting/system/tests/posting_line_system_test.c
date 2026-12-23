#include "ctest/ctest.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/sim/queuesim/queuesim.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_bench.h"

static posting_bench bench;
static evwire_report report;

static const queuesim_place place = {
    .plan = &bench.plan, .system = &posting_system, .number = 0, .services = CHANNELS_SERVICE_PHOTO_NET,
    .tick = CHANNELS_CLOCK_TICK, .want = CHANNELS_OUTCALL_WANT, .go = CHANNELS_OUTCALL_GO,
    .done = CHANNELS_OUTCALL_DONE};

static void t_a_full_queue_of_all_channels_goes_in_order_over_a_restart(ctest_t *test) {
    queuesim_result result;
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &report));
    CHECK(test, queuesim_run(&place, &result));
    CHECK_EQ_U64(test, result.waiting, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.first_gos, CHANNELS_SERVICE_PHOTO_NET);
    CHECK_EQ_U64(test, result.most_gos, CHANNELS_SERVICE_PHOTO_NET);
    CHECK(test, result.same_after_replay);
    CHECK_EQ_U64(test, result.kept, OUTCALL_QUEUE_SLOTS - CHANNELS_SERVICE_PHOTO_NET);
    CHECK_EQ_U64(test, result.went_once, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.ended_once, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.out_of_order, 0);
    CHECK_EQ_U64(test, result.others, 0);
    CHECK_EQ_U64(test, result.left, 0);
}

CTEST_SUITE("posting_line_system",
            {"a_full_queue_of_all_channels_goes_in_order_over_a_restart",
            t_a_full_queue_of_all_channels_goes_in_order_over_a_restart})
