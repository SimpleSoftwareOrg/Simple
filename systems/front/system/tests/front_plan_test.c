#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"
#include "systems/front/system/tests/front_rig.h"
#include "systems/front/system/tests/golden_rows.h"

enum { RIG_DECLARE_INSTANCE = 5 };

enum { KINDS = 512, REFS = 1024, INSTANCES = 32, MEASURED_BOUND = 1851712, BOUND_PER_FRAGMENT_BIND = 65552 };

static evplan plan;
static evwire_report report;
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];

static evplan_rc build_plan(void) {
    evplan_args args = {.application = rig_app(), .mode = EVWIRE_STRICT,
                        .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}};
    return evplan_build(&plan, &args, &report);
}

static uint64_t larger(uint64_t first, uint64_t second) {
    return first > second ? first : second;
}

static uint64_t largest_input_bound(void) {
    uint64_t bound = evplan_step_bound(&plan, RIG_FRONT, EV_KIND_STARTED, false);
    for (uint16_t index = 0; index < front_system.input_count; index++) {
        bound = larger(bound, evplan_step_bound(&plan, RIG_FRONT, front_system.inputs[index].kind, false));
    }
    return bound;
}

static uint64_t largest_routed_bound(void) {
    uint64_t bound = evplan_step_bound(&plan, RIG_FRONT, EV_KIND_STEP_REFUSED, true);
    for (uint16_t index = 0; index < rig_app()->route_count; index++) {
        const ev_route *route = &rig_app()->routes[index];
        if (route->into == RIG_FRONT) bound = larger(bound, evplan_step_bound(&plan, RIG_FRONT, route->into_kind, true));
    }
    return bound;
}

static uint64_t front_bound(void) {
    return larger(largest_input_bound(), largest_routed_bound());
}

static void t_the_strict_plan_builds_with_front_as_system_4(ctest_t *test) {
    CHECK_EQ_U64(test, build_plan(), EVPLAN_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
    CHECK_EQ_U64(test, evplan_system_count(&plan), 4);
    CHECK_EQ_U64(test, FRONT_SYSTEM_NUMBER, RIG_FRONT + 1u);
}

static void t_the_measured_step_bound_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, build_plan(), EVPLAN_OK);
    CHECK_EQ_U64(test, front_bound(), MEASURED_BOUND);
}

static void t_the_clock_tick_bound_is_the_largest(ctest_t *test) {
    CHECK_EQ_U64(test, build_plan(), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(&plan, RIG_FRONT, MCP_CLOCK_TICK, false), front_bound());
}

static void t_the_step_bytes_are_the_power_of_two_above_the_bound(ctest_t *test) {
    uint64_t bound = 0;
    CHECK_EQ_U64(test, build_plan(), EVPLAN_OK);
    bound = front_bound() + EV_STEP_REFUSAL_BYTES +
            (uint64_t)(FRONT_SERVE_BINDS - FRONT_LEGACY_SERVE_BINDS) * BOUND_PER_FRAGMENT_BIND;
    CHECK(test, bound <= front_system.step_bytes);
    CHECK(test, bound > front_system.step_bytes / 2u);
    CHECK_EQ_U64(test, evplan_step_bytes(&plan, RIG_FRONT), front_system.step_bytes);
}

static ev_route kept_routes[RIG_ROUTES_MAX];

static evplan_rc build_without(uint16_t first_kind, uint16_t second_kind) {
    ev_application application = *rig_app();
    uint16_t kept = 0;
    evplan_args args = {.application = &application, .mode = EVWIRE_STRICT,
                        .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}};
    for (uint16_t index = 0; index < rig_app()->route_count; index++) {
        const ev_route *route = &rig_app()->routes[index];
        if (route->from == RIG_FRONT && (route->from_kind == first_kind || route->from_kind == second_kind)) continue;
        kept_routes[kept++] = *route;
    }
    application.routes = kept_routes;
    application.route_count = kept;
    return evplan_build(&plan, &args, &report);
}

static void t_mcpserve_slots_bind_the_present_systems(ctest_t *test) {
    const ev_instance *serve = &front_system.subsystems[0].instances[1];
    CHECK_EQ_U64(test, serve->bind_count, FRONT_SERVE_BINDS + FRONT_BLOB_BINDS);
    CHECK_EQ_U64(test, rig_front()->subsystems[0].instances[1].bind_count, FRONT_LEGACY_SERVE_BINDS);
    CHECK(test, rig_front()->subsystems[0].instances[1].binds == serve->binds);
    const declare_state *declared = rig_front()->subsystems[0].instances[RIG_DECLARE_INSTANCE].initial;
    CHECK_EQ_U64(test, declared->table.family_count, FRONT_LEGACY_FAMILIES);
    CHECK_EQ_U64(test, declared->table.action_count, FRONT_LEGACY_ACTIONS);
    CHECK(test, declared->table.families == front_table.families);
    CHECK_EQ_U64(test, serve->binds[1].slot, MCPSERVE_ENVELOPE_SLOT_FIRST + 1u);
    CHECK_EQ_U64(test, serve->binds[1].kind, MCP_CALL_REQUEST_2);
    CHECK_EQ_U64(test, serve->binds[2].slot, MCPSERVE_ENVELOPE_SLOT_FIRST + 2u);
    CHECK_EQ_U64(test, serve->binds[2].kind, MCP_CALL_REQUEST_3);
    CHECK_EQ_U64(test, build_without(0, 0), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_system_count(&plan), 4);
}

static void t_a_bound_slot_without_its_system_does_not_plan(ctest_t *test) {
    CHECK(test, build_without(MCP_CALL_REQUEST_2, 0) != EVPLAN_OK);
    CHECK(test, build_without(MCP_CALL_REQUEST_3, 0) != EVPLAN_OK);
    CHECK(test, build_without(MCP_CALL_REQUEST_2, MCP_CALL_REQUEST_3) != EVPLAN_OK);
    CHECK_EQ_U64(test, build_without(MCP_CALL_REQUEST_1, 0) != EVPLAN_OK, 1);
}

CTEST_SUITE("front_plan",
            {"the_strict_plan_builds_with_front_as_system_4", t_the_strict_plan_builds_with_front_as_system_4},
            {"the_measured_step_bound_is_pinned", t_the_measured_step_bound_is_pinned},
            {"the_clock_tick_bound_is_the_largest", t_the_clock_tick_bound_is_the_largest},
            {"the_step_bytes_are_the_power_of_two_above_the_bound",
             t_the_step_bytes_are_the_power_of_two_above_the_bound},
            {"mcpserve_slots_bind_the_present_systems", t_mcpserve_slots_bind_the_present_systems},
            {"a_bound_slot_without_its_system_does_not_plan", t_a_bound_slot_without_its_system_does_not_plan})
