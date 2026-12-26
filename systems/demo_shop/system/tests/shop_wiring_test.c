#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/demo_shop/system/shop_system.h"
#include "systems/demo_shop/till/catalog/till_catalog.h"
#include "systems/demo_shop/till/orders/orders.h"
#include "systems/demo_shop/till/payments/payments.h"

enum { WIRING_KINDS = 64, WIRING_REFS = 128, WIRING_INSTANCES = 4 };

static const ev_system *const systems[1] = {&shop_system};
static const ev_application application = {.name = "bench", .systems = systems, .system_count = 1};
static _Alignas(8) evplan_kind kinds[WIRING_KINDS];
static _Alignas(8) evplan_ref refs[WIRING_REFS];
static _Alignas(8) evplan_instance instances[WIRING_INSTANCES];
static evplan plan;

static void t_the_shop_passes_the_wiring_check(ctest_t *test) {
    evwire_report report;
    evwire_args args = {.application = &application, .mode = EVWIRE_STRICT};
    CHECK_EQ_U64(test, evwire_check(&args, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
}

static void t_the_plan_builds_strictly(ctest_t *test) {
    evwire_report report;
    evplan_args args = {.application = &application, .mode = EVWIRE_STRICT,
                        .tables = {.kinds = kinds, .kind_cap = WIRING_KINDS, .refs = refs, .ref_cap = WIRING_REFS,
                                   .instances = instances, .instance_cap = WIRING_INSTANCES}};
    CHECK_EQ_U64(test, evplan_build(&plan, &args, &report), EVPLAN_OK);
    CHECK(test, plan.built);
}

static void t_the_shop_has_one_subsystem_and_three_instances(ctest_t *test) {
    const ev_subsystem *till = &shop_system.subsystems[0];
    CHECK_EQ_STR(test, shop_system.name, "shop");
    CHECK_EQ_U64(test, shop_system.subsystem_count, 1);
    CHECK_EQ_STR(test, till->name, "till");
    CHECK(test, till->catalog == &till_catalog);
    CHECK_EQ_U64(test, till->instance_count, 3);
    CHECK(test, till->instances[0].module == &orders_module);
    CHECK(test, till->instances[1].module == &payments_module);
    CHECK(test, till->instances[2].module == &outcall_module);
    for (uint16_t index = 0; index < 3u; index++) {
        CHECK_EQ_U64(test, till->instances[index].state_bytes, till->instances[index].module->state_bytes);
    }
}

static void t_the_queue_knows_the_system_it_serves(ctest_t *test) {
    const outcall_state *initial = shop_system.subsystems[0].instances[2].initial;
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK_EQ_U64(test, initial->blobs.system, SHOP_SYSTEM_NUMBER);
}

static void t_the_borders_and_the_budgets(ctest_t *test) {
    CHECK_EQ_U64(test, shop_system.input_count, 4);
    CHECK_EQ_U64(test, shop_system.outlet_count, 3);
    CHECK_EQ_U64(test, shop_system.inputs[0].kind, TILL_ASK);
    CHECK_EQ_U64(test, shop_system.outlets[0].kind, TILL_ANSWER);
    CHECK_EQ_U64(test, shop_system.step_bytes, 524288);
    CHECK_EQ_U64(test, shop_system.inbox_bytes, 131072);
    CHECK_EQ_U64(test, shop_system.inbox_inputs, 16);
}

CTEST_SUITE("shop_wiring",
            {"the_shop_passes_the_wiring_check", t_the_shop_passes_the_wiring_check},
            {"the_plan_builds_strictly", t_the_plan_builds_strictly},
            {"the_shop_has_one_subsystem_and_three_instances", t_the_shop_has_one_subsystem_and_three_instances},
            {"the_queue_knows_the_system_it_serves", t_the_queue_knows_the_system_it_serves},
            {"the_borders_and_the_budgets", t_the_borders_and_the_budgets})
