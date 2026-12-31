#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/mix/tally/tally.h"
#include "systems/trade/mix/mix_attend/mix_attend.h"
#include "systems/trade/mix/mix_free/mix_free.h"
#include "systems/trade/mix/mix_scheme/mix_scheme.h"
#include "systems/trade/mix/mix_backfill/mix_backfill.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/trade/mix/mix_status/mix_status.h"
#include "systems/trade/mix/mix_sold/mix_sold.h"
#include "systems/trade/mix/mix_views/mix_views.h"
#include "systems/trade/recipes/catalog/recipes_catalog.h"
#include "systems/trade/recipes/recipes_ask/recipes_ask.h"
#include "systems/trade/recipes/recipes_drained/recipes_drained.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"
#include "systems/trade/recipes/recipes_sold/recipes_sold.h"
#include "systems/trade/supply/catalog/supply_catalog.h"
#include "systems/trade/supply/supply_ask/supply_ask.h"
#include "systems/trade/supply/supply_keep/supply_keep.h"
#include "systems/trade/supply/supply_nights/supply_nights.h"
#include "systems/trade/supply/supply_report/supply_report.h"
#include "systems/trade/supply/supply_staff/supply_staff.h"
#include "systems/trade/system/tests/trade_bench.h"
#include "systems/trade/system/trade_system.h"

static trade_bench bench;
static evwire_report report;

static void t_trade_declares_mix_with_its_eleven_instances(ctest_t *test) {
    static const ev_module *const modules[TRADE_MIX_INSTANCES] = {&mix_sales_module, &tally_module, &mix_status_module,
                                                                   &declare_module, &call_5_module, &mix_sold_module,
                                                                   &mix_views_module, &mix_backfill_module, &mix_attend_module,
                                                                   &mix_scheme_module, &mix_free_module};
    CHECK_EQ_STR(test, trade_system.name, "trade");
    CHECK_EQ_U64(test, trade_system.subsystem_count, 3);
    CHECK_EQ_STR(test, trade_system.subsystems[0].name, "mix");
    CHECK(test, trade_system.subsystems[0].catalog == &mix_catalog);
    CHECK_EQ_U64(test, trade_system.subsystems[0].instance_count, 11);
    for (uint16_t index = 0; index < TRADE_MIX_INSTANCES; index++) {
        CHECK(test, trade_system.subsystems[0].instances[index].module == modules[index]);
    }
    CHECK_EQ_U64(test, TRADE_MIX_SLOT, 1);
    CHECK_EQ_U64(test, TRADE_SYSTEM_NUMBER, 5);
    CHECK(test, trade_system.foreign == &trade_foreign);
}

static void t_trade_declares_recipes_second_with_its_six_instances(ctest_t *test) {
    static const ev_module *const modules[TRADE_RECIPES_INSTANCES] = {&recipes_keep_module, &recipes_ask_module,  &declare_module,
                                                                       &call_5_module,       &recipes_sold_module, &recipes_drained_module};
    CHECK_EQ_STR(test, trade_system.subsystems[1].name, "recipes");
    CHECK(test, trade_system.subsystems[1].catalog == &recipes_catalog);
    CHECK_EQ_U64(test, trade_system.subsystems[1].instance_count, 6);
    for (uint16_t index = 0; index < TRADE_RECIPES_INSTANCES; index++) {
        CHECK(test, trade_system.subsystems[1].instances[index].module == modules[index]);
    }
    CHECK_EQ_U64(test, TRADE_RECIPES_SLOT, 2);
}

static bool bound_to(const ev_instance *instance, uint16_t bind, uint16_t slot, uint16_t kind) {
    return bind < instance->bind_count && instance->binds[bind].slot == slot && instance->binds[bind].kind == kind;
}

static void t_recipes_binds_the_sales_and_the_articles(ctest_t *test) {
    const ev_instance *instances = trade_system.subsystems[1].instances;
    CHECK(test, instances[0].bind_count == 1 && bound_to(&instances[0], 0, RECIPES_KEEP_BIND_ARTICLE, SUPPLY_ARTICLE_SET));
    CHECK(test, instances[4].bind_count == 1 && bound_to(&instances[4], 0, RECIPES_SOLD_BIND_NIGHT_SOLD, MIX_NIGHT_SOLD));
    CHECK_EQ_U64(test, instances[5].bind_count, 2);
    CHECK(test, bound_to(&instances[5], 0, RECIPES_DRAINED_BIND_NIGHT_SOLD, MIX_NIGHT_SOLD));
    CHECK(test, bound_to(&instances[5], 1, RECIPES_DRAINED_BIND_ARTICLE, SUPPLY_ARTICLE_SET));
}

static void t_trade_declares_supply_third_with_its_seven_instances(ctest_t *test) {
    static const ev_module *const modules[TRADE_SUPPLY_INSTANCES] = {&supply_keep_module, &supply_ask_module, &declare_module,
                                                                      &call_5_module, &supply_staff_module, &supply_nights_module,
                                                                      &supply_report_module};
    CHECK_EQ_STR(test, trade_system.subsystems[2].name, "supply");
    CHECK(test, trade_system.subsystems[2].catalog == &supply_catalog);
    CHECK_EQ_U64(test, trade_system.subsystems[2].instance_count, 7);
    CHECK(test, trade_system.subsystems[2].instances[5].binds[0].kind == RECIPES_NIGHT_DRAINED);
    for (uint16_t index = 0; index < TRADE_SUPPLY_INSTANCES; index++) {
        CHECK(test, trade_system.subsystems[2].instances[index].module == modules[index]);
    }
    CHECK_EQ_U64(test, TRADE_SUPPLY_SLOT, 3);
}

static void t_trade_takes_the_ticks_and_sends_the_wakes(ctest_t *test) {
    CHECK_EQ_U64(test, trade_system.input_count, 3);
    CHECK_EQ_U64(test, trade_system.inputs[0].kind, MIX_CLOCK_TICK);
    CHECK_EQ_U64(test, trade_system.inputs[1].kind, RECIPES_CLOCK_TICK);
    CHECK_EQ_U64(test, trade_system.inputs[2].kind, SUPPLY_CLOCK_TICK);
    CHECK_EQ_U64(test, trade_system.outlet_count, 3);
    CHECK_EQ_U64(test, trade_system.outlets[0].kind, MIX_CLOCK_WAKE);
    CHECK_EQ_U64(test, trade_system.outlets[1].kind, RECIPES_CLOCK_WAKE);
    CHECK_EQ_U64(test, trade_system.outlets[2].kind, SUPPLY_CLOCK_WAKE);
}

static void t_trade_budgets_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, trade_system.step_bytes, 819200);
    CHECK_EQ_U64(test, trade_system.inbox_bytes, 4096);
    CHECK_EQ_U64(test, trade_system.inbox_inputs, 3);
}

static void t_trade_with_its_sources_passes_the_wiring_check(ctest_t *test) {
    trade_bench_describe(&bench);
    CHECK_EQ_U64(test, trade_bench_check(&bench, EVWIRE_BENCH, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, trade_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.kind, EVWIRE_NONE);
}

static void t_trade_with_its_sources_plan_builds_in_both_modes(ctest_t *test) {
    trade_bench_describe(&bench);
    CHECK_EQ_U64(test, trade_bench_build(&bench, EVWIRE_BENCH, &report), EVPLAN_OK);
    CHECK(test, bench.plan.built);
    trade_bench_describe(&bench);
    CHECK_EQ_U64(test, trade_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    CHECK(test, bench.plan.built);
}

static ev_route kept[TRADE_BENCH_ROUTES];

static void keep_all_but(uint16_t removed) {
    uint16_t count = 0;
    for (uint16_t index = 0; index < TRADE_BENCH_ROUTES; index++) {
        if (index != removed) kept[count++] = trade_bench_routes[index];
    }
    bench.application.routes = kept;
    bench.application.route_count = count;
}

static void t_each_route_but_the_declare_rows_removed_fails_strict(ctest_t *test) {
    uint16_t passed[TRADE_BENCH_ROUTES] = {0};
    uint16_t count = 0;
    for (uint16_t index = 0; index < TRADE_BENCH_ROUTES; index++) {
        trade_bench_describe(&bench);
        keep_all_but(index);
        if (trade_bench_build(&bench, EVWIRE_STRICT, &report) == EVPLAN_OK) passed[count++] = index;
    }
    CHECK_EQ_U64(test, count, 3);
    CHECK_EQ_U64(test, trade_bench_routes[passed[0]].from_kind, MIX_DECLARE_ROW);
    CHECK_EQ_U64(test, trade_bench_routes[passed[1]].from_kind, RECIPES_DECLARE_ROW);
    CHECK_EQ_U64(test, trade_bench_routes[passed[2]].from_kind, SUPPLY_DECLARE_ROW);
}

CTEST_SUITE("trade_system",
            {"trade_declares_mix_with_its_eleven_instances", t_trade_declares_mix_with_its_eleven_instances},
            {"trade_declares_recipes_second_with_its_six_instances", t_trade_declares_recipes_second_with_its_six_instances},
            {"recipes_binds_the_sales_and_the_articles", t_recipes_binds_the_sales_and_the_articles},
            {"trade_declares_supply_third_with_its_seven_instances", t_trade_declares_supply_third_with_its_seven_instances},
            {"trade_takes_the_ticks_and_sends_the_wakes", t_trade_takes_the_ticks_and_sends_the_wakes},
            {"trade_budgets_are_pinned", t_trade_budgets_are_pinned},
            {"trade_with_its_sources_passes_the_wiring_check", t_trade_with_its_sources_passes_the_wiring_check},
            {"trade_with_its_sources_plan_builds_in_both_modes", t_trade_with_its_sources_plan_builds_in_both_modes},
            {"each_route_but_the_declare_rows_removed_fails_strict", t_each_route_but_the_declare_rows_removed_fails_strict})
