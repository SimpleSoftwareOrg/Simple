#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_ask/knowhow_ask.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/house/knowhow/knowhow_status/knowhow_status.h"
#include "systems/house/knowhow/knowhow_tally/knowhow_tally.h"
#include "systems/house/shared/house_roles/house_roles.h"
#include "systems/house/system/house_system.h"
#include "systems/house/system/tests/house_bench.h"

static house_bench bench;
static evwire_report report;
static ev_route kept[HOUSE_BENCH_ROUTES];

static void t_house_declares_knowhow_with_its_six_instances_and_the_roles(ctest_t *test) {
    static const ev_module *const modules[HOUSE_KNOWHOW_INSTANCES] = {&knowhow_tally_module, &knowhow_keep_module,
                                                                       &knowhow_status_module, &knowhow_ask_module,
                                                                       &declare_module, &call_6_module};
    CHECK_EQ_STR(test, house_system.name, "house");
    CHECK_EQ_U64(test, house_system.subsystem_count, 1);
    CHECK_EQ_STR(test, house_system.subsystems[0].name, "knowhow");
    CHECK(test, house_system.subsystems[0].catalog == &knowhow_catalog);
    CHECK_EQ_U64(test, house_system.subsystems[0].instance_count, 6);
    CHECK_EQ_U64(test, house_system.shared_count, 1);
    CHECK(test, house_system.shared[0].module == &house_roles_module);
    for (uint16_t index = 0; index < HOUSE_KNOWHOW_INSTANCES; index++) {
        CHECK(test, house_system.subsystems[0].instances[index].module == modules[index]);
    }
    CHECK_EQ_U64(test, HOUSE_KNOWHOW_SLOT, 1);
    CHECK_EQ_U64(test, HOUSE_SYSTEM_NUMBER, 6);
    CHECK(test, house_system.foreign == &house_foreign);
}

static void t_house_takes_tick_and_stored_blob_and_sends_wake_and_blob_writes(ctest_t *test) {
    CHECK_EQ_U64(test, house_system.input_count, 2);
    CHECK_EQ_U64(test, house_system.inputs[0].kind, KNOWHOW_CLOCK_TICK);
    CHECK_EQ_U64(test, house_system.inputs[1].kind, KNOWHOW_IO_BLOB_STORED);
    CHECK_EQ_U64(test, house_system.outlet_count, 3);
    CHECK_EQ_U64(test, house_system.outlets[0].kind, KNOWHOW_CLOCK_WAKE);
    CHECK_EQ_U64(test, house_system.outlets[1].kind, KNOWHOW_IO_BLOB_PART);
    CHECK_EQ_U64(test, house_system.outlets[2].kind, KNOWHOW_IO_BLOB_CLOSE);
}

static void t_house_budgets_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, house_system.step_bytes, 524288);
    CHECK_EQ_U64(test, house_system.inbox_bytes, 4096);
    CHECK_EQ_U64(test, house_system.inbox_inputs, 1);
}

static void t_house_with_its_sources_passes_the_wiring_check(ctest_t *test) {
    house_bench_describe(&bench);
    CHECK_EQ_U64(test, house_bench_check(&bench, EVWIRE_BENCH, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, house_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.kind, EVWIRE_NONE);
}

static void t_house_with_its_sources_plan_builds_in_both_modes(ctest_t *test) {
    house_bench_describe(&bench);
    CHECK_EQ_U64(test, house_bench_build(&bench, EVWIRE_BENCH, &report), EVPLAN_OK);
    CHECK(test, bench.plan.built);
    house_bench_describe(&bench);
    CHECK_EQ_U64(test, house_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    CHECK(test, bench.plan.built);
}

static void keep_all_but(uint16_t removed) {
    uint16_t count = 0;
    for (uint16_t index = 0; index < HOUSE_BENCH_ROUTES; index++) {
        if (index != removed) kept[count++] = house_bench_routes[index];
    }
    bench.application.routes = kept;
    bench.application.route_count = count;
}

static void t_each_route_but_declare_row_removed_fails_strict(ctest_t *test) {
    uint16_t passed = HOUSE_BENCH_ROUTES;
    uint16_t count = 0;
    for (uint16_t index = 0; index < HOUSE_BENCH_ROUTES; index++) {
        house_bench_describe(&bench);
        keep_all_but(index);
        if (house_bench_build(&bench, EVWIRE_STRICT, &report) == EVPLAN_OK) {
            passed = index;
            count++;
        }
    }
    CHECK_EQ_U64(test, count, 1);
    CHECK_EQ_U64(test, house_bench_routes[passed].from_kind, KNOWHOW_DECLARE_ROW);
}

static void t_the_routes_are_seventeen_in_and_two_out(ctest_t *test) {
    uint16_t into = 0;
    for (uint16_t index = 0; index < HOUSE_BENCH_ROUTES; index++) {
        if (house_bench_routes[index].into == HOUSE_BENCH_HOUSE) into++;
    }
    CHECK_EQ_U64(test, into, 17);
    CHECK_EQ_U64(test, HOUSE_BENCH_ROUTES - into, 2);
}

CTEST_SUITE("house_system",
            {"house_declares_knowhow_with_its_six_instances_and_the_roles",
             t_house_declares_knowhow_with_its_six_instances_and_the_roles},
            {"house_takes_tick_and_stored_blob_and_sends_wake_and_blob_writes", t_house_takes_tick_and_stored_blob_and_sends_wake_and_blob_writes},
            {"house_budgets_are_pinned", t_house_budgets_are_pinned},
            {"house_with_its_sources_passes_the_wiring_check", t_house_with_its_sources_passes_the_wiring_check},
            {"house_with_its_sources_plan_builds_in_both_modes", t_house_with_its_sources_plan_builds_in_both_modes},
            {"each_route_but_declare_row_removed_fails_strict", t_each_route_but_declare_row_removed_fails_strict},
            {"the_routes_are_seventeen_in_and_two_out", t_the_routes_are_seventeen_in_and_two_out})
