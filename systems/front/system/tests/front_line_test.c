#include "ctest/ctest.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/sim/queuesim/queuesim.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/tests/front_rig.h"

enum { LINE_KINDS = 512, LINE_REFS = 1024, LINE_INSTANCES = 32 };

static evplan plan;
static evwire_report report;
static evplan_kind kinds[LINE_KINDS];
static evplan_ref refs[LINE_REFS];
static evplan_instance instances[LINE_INSTANCES];

static const queuesim_place place = {
    .plan = &plan, .system = &front_system, .number = RIG_FRONT, .services = 1,
    .tick = MCP_CLOCK_TICK, .want = MCP_OUTCALL_WANT, .go = MCP_OUTCALL_GO, .done = MCP_OUTCALL_DONE};

static void t_a_full_queue_goes_in_order_over_a_restart(ctest_t *test) {
    evplan_args args = {.application = rig_app(), .mode = EVWIRE_STRICT,
                        .tables = {kinds, LINE_KINDS, refs, LINE_REFS, instances, LINE_INSTANCES}};
    queuesim_result result;
    CHECK_EQ_U64(test, evplan_build(&plan, &args, &report), EVPLAN_OK);
    CHECK(test, queuesim_run(&place, &result));
    CHECK_EQ_U64(test, result.waiting, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.first_gos, 1);
    CHECK_EQ_U64(test, result.most_gos, 1);
    CHECK(test, result.same_after_replay);
    CHECK_EQ_U64(test, result.kept, OUTCALL_QUEUE_SLOTS - 1);
    CHECK_EQ_U64(test, result.went_once, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.ended_once, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, result.out_of_order, 0);
    CHECK_EQ_U64(test, result.others, 0);
    CHECK_EQ_U64(test, result.left, 0);
}

CTEST_SUITE("front_line",
            {"a_full_queue_goes_in_order_over_a_restart", t_a_full_queue_goes_in_order_over_a_restart})
