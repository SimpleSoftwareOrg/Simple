#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/house/cases/cases_ask/cases_ask.h"
#include "systems/house/cases/cases_audit/cases_audit.h"
#include "systems/house/cases/cases_due/cases_due.h"
#include "systems/house/cases/cases_export/cases_export.h"
#include "systems/house/cases/cases_file/cases_file.h"
#include "systems/house/cases/cases_gate/cases_gate.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_media/cases_media.h"
#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_ask/knowhow_ask.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/house/knowhow/knowhow_status/knowhow_status.h"
#include "systems/house/knowhow/knowhow_store/knowhow_store.h"
#include "systems/house/knowhow/knowhow_tally/knowhow_tally.h"
#include "systems/house/shared/house_roles/house_roles.h"
#include "systems/house/system/house_system.h"
#include "systems/house/system/tests/house_bench.h"

static house_bench bench;
static evwire_report report;
static ev_route kept[HOUSE_BENCH_ROUTES];

static void t_house_declares_knowhow_with_its_seven_instances_and_the_roles(ctest_t *test) {
    static const ev_module *const modules[HOUSE_KNOWHOW_INSTANCES] = {&knowhow_tally_module, &knowhow_keep_module,
                                                                       &knowhow_status_module, &knowhow_ask_module,
                                                                       &declare_module, &call_6_module, &knowhow_store_module};
    CHECK_EQ_STR(test, house_system.name, "house");
    CHECK_EQ_U64(test, house_system.subsystem_count, 2);
    CHECK_EQ_STR(test, house_system.subsystems[0].name, "knowhow");
    CHECK(test, house_system.subsystems[0].catalog == &knowhow_catalog);
    CHECK_EQ_U64(test, house_system.subsystems[0].instance_count, 7);
    CHECK_EQ_U64(test, house_system.shared_count, 1);
    CHECK(test, house_system.shared[0].module == &house_roles_module);
    for (uint16_t index = 0; index < HOUSE_KNOWHOW_INSTANCES; index++) {
        CHECK(test, house_system.subsystems[0].instances[index].module == modules[index]);
    }
    CHECK_EQ_U64(test, HOUSE_KNOWHOW_SLOT, 1);
    CHECK_EQ_U64(test, HOUSE_SYSTEM_NUMBER, 6);
    CHECK(test, house_system.foreign == &house_foreign);
}

static void t_house_declares_cases_in_slot_two_with_ten_instances(ctest_t *test) {
    static const ev_module *const modules[HOUSE_CASES_INSTANCES] = {
        &cases_keep_module, &cases_file_module, &cases_media_module, &cases_audit_module, &cases_ask_module,
        &cases_gate_module, &cases_export_module, &cases_due_module, &declare_module, &call_6_module};
    const declare_state *initial = house_system.subsystems[1].instances[8].initial;
    CHECK_EQ_STR(test, house_system.subsystems[1].name, "cases");
    CHECK(test, house_system.subsystems[1].catalog == &cases_catalog);
    CHECK_EQ_U64(test, house_system.subsystems[1].instance_count, 10);
    for (uint16_t index = 0; index < HOUSE_CASES_INSTANCES; index++) {
        CHECK(test, house_system.subsystems[1].instances[index].module == modules[index]);
    }
    CHECK_EQ_U64(test, HOUSE_CASES_SLOT, 2);
    CHECK(test, initial != NULL && initial->table.tools == cases_rows && initial->table.tool_count == 20u);
    CHECK(test, initial != NULL && initial->progress.own.system == 6u && initial->progress.own.slot == 2u);
}

static uint32_t erases(const ev_handler *handler) {
    for (uint16_t index = 0; index < handler->emit_count; index++) {
        if (handler->emits[index].kind == CASES_ERASED) return 1;
    }
    return 0;
}

static uint32_t erasing_handlers(const ev_module *module) {
    uint32_t found = 0;
    for (uint16_t index = 0; index < module->handler_count; index++) found += erases(&module->handlers[index]);
    return found;
}

static void t_only_a_call_can_erase(ctest_t *test) {
    const ev_subsystem *cases = &house_system.subsystems[1];
    uint32_t found = 0;
    for (uint16_t index = 0; index < cases->instance_count; index++) found += erasing_handlers(cases->instances[index].module);
    CHECK_EQ_U64(test, found, 1);
    CHECK_EQ_U64(test, erasing_handlers(&cases_ask_module), 1);
    CHECK_EQ_U64(test, cases_ask_module.handler_count, 1);
    CHECK_EQ_U64(test, cases_ask_module.handlers[0].kind, CASES_CALL_ASKED);
}

static void t_house_takes_tick_and_stored_blob_and_sends_wake_and_blob_writes(ctest_t *test) {
    CHECK_EQ_U64(test, house_system.input_count, 7);
    CHECK_EQ_U64(test, house_system.inputs[0].kind, KNOWHOW_CLOCK_TICK);
    CHECK_EQ_U64(test, house_system.inputs[1].kind, KNOWHOW_IO_BLOB_STORED);
    CHECK_EQ_U64(test, house_system.inputs[2].kind, CASES_CLOCK_TICK);
    CHECK_EQ_U64(test, house_system.outlet_count, 13);
    CHECK_EQ_U64(test, house_system.outlets[0].kind, KNOWHOW_CLOCK_WAKE);
    CHECK_EQ_U64(test, house_system.outlets[1].kind, KNOWHOW_IO_BLOB_PART);
    CHECK_EQ_U64(test, house_system.outlets[2].kind, KNOWHOW_IO_BLOB_CLOSE);
    CHECK_EQ_U64(test, house_system.outlets[3].kind, CASES_CLOCK_WAKE);
}

static void t_house_takes_and_answers_the_media_handlers_events(ctest_t *test) {
    CHECK_EQ_U64(test, house_system.inputs[3].kind, CASES_UPLOAD_ASKED);
    CHECK_EQ_U64(test, house_system.inputs[4].kind, CASES_UPLOAD_FINISHED);
    CHECK_EQ_U64(test, house_system.inputs[5].kind, CASES_UPLOAD_SENT);
    for (uint16_t index = 0; index < 3u; index++) {
        CHECK_EQ_U64(test, house_system.outlets[4u + index].kind, house_system.inputs[3u + index].kind);
    }
    CHECK_EQ_U64(test, house_system.outlets[7].kind, CASES_UPLOAD_ANSWER);
    CHECK_EQ_U64(test, house_system.outlets[8].kind, CASES_UPLOAD_SERVE);
    CHECK_EQ_U64(test, house_system.outlets[9].kind, CASES_UPLOAD_REVOKED);
    CHECK_EQ_U64(test, house_system.outlets[10].kind, CASES_UPLOAD_SWEEP);
}

static void t_house_asks_the_export_driver_and_hears_it(ctest_t *test) {
    CHECK_EQ_U64(test, house_system.inputs[6].kind, CASES_EXPORT_WRITTEN);
    CHECK_EQ_U64(test, house_system.outlets[11].kind, CASES_EXPORT_WRITE);
    CHECK_EQ_U64(test, house_system.outlets[12].kind, CASES_EXPORT_DROP);
}

static void t_no_text_is_made_that_nobody_asked_for(ctest_t *test) {
    static unsigned char bytes[64];
    house_export_ask ask = {.case_id = 1, .editor = 1};
    house_export made = house_export_make(&ask, bytes, sizeof bytes);
    CHECK_EQ_U64(test, made.outcome, EXPORT_NO_CASE);
    CHECK_EQ_U64(test, made.len, 0);
    CHECK_EQ_U64(test, bytes[0], 0);
}

static void t_house_budgets_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, house_system.step_bytes, 1048576);
    CHECK_EQ_U64(test, house_system.inbox_bytes, 8192);
    CHECK_EQ_U64(test, house_system.inbox_inputs, 4);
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
    CHECK_EQ_U64(test, count, 2);
    CHECK_EQ_U64(test, house_bench_routes[passed].from_kind, CASES_DECLARE_ROW);
}

static void t_the_routes_are_seventeen_in_and_five_out(ctest_t *test) {
    uint16_t into = 0;
    for (uint16_t index = 0; index < HOUSE_BENCH_ROUTES; index++) {
        if (house_bench_routes[index].into == HOUSE_BENCH_HOUSE) into++;
    }
    CHECK_EQ_U64(test, into, 17);
    CHECK_EQ_U64(test, HOUSE_BENCH_ROUTES - into, 5);
    CHECK_EQ_U64(test, house_bench_routes[19].from_kind, CASES_CALL_REPLY);
    CHECK_EQ_U64(test, house_bench_routes[20].from_kind, CASES_DECLARE_ROW);
    CHECK_EQ_U64(test, house_bench_routes[21].from_kind, HOUSE_FOREIGN_NOTIFY_RAISE);
    CHECK_EQ_U64(test, house_bench_routes[21].into_kind, NOTIFY_RAISE);
}

CTEST_SUITE("house_system",
            {"house_declares_knowhow_with_its_seven_instances_and_the_roles",
             t_house_declares_knowhow_with_its_seven_instances_and_the_roles},
            {"house_declares_cases_in_slot_two_with_ten_instances", t_house_declares_cases_in_slot_two_with_ten_instances},
            {"only_a_call_can_erase", t_only_a_call_can_erase},
            {"house_takes_tick_and_stored_blob_and_sends_wake_and_blob_writes", t_house_takes_tick_and_stored_blob_and_sends_wake_and_blob_writes},
            {"house_takes_and_answers_the_media_handlers_events", t_house_takes_and_answers_the_media_handlers_events},
            {"house_asks_the_export_driver_and_hears_it", t_house_asks_the_export_driver_and_hears_it},
            {"no_text_is_made_that_nobody_asked_for", t_no_text_is_made_that_nobody_asked_for},
            {"house_budgets_are_pinned", t_house_budgets_are_pinned},
            {"house_with_its_sources_passes_the_wiring_check", t_house_with_its_sources_passes_the_wiring_check},
            {"house_with_its_sources_plan_builds_in_both_modes", t_house_with_its_sources_plan_builds_in_both_modes},
            {"each_route_but_declare_row_removed_fails_strict", t_each_route_but_declare_row_removed_fails_strict},
            {"the_routes_are_seventeen_in_and_five_out", t_the_routes_are_seventeen_in_and_five_out})
