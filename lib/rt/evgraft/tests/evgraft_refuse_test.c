#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evgraft/tests/evgraft_demo_app.h"
#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"
#include "lib/rt/evgraft/tests/evgraft_kit.h"
#include "lib/rt/evplan/evplan.h"

static evgraft_kit_buf refuse_buf;
static evgraft_kit_plan refuse_plan;
static evgraft_twin_data bad_twin;
static evgraft_twin_grown grown;

static void t_another_layout_with_the_same_name_is_refused(ctest_t *test) {
    evgraft_report report;
    evgraft_twin_copy(&bad_twin);
    bad_twin.ask_fields[1].scalar = EV_U64;
    CHECK_EQ_I64(test, evgraft_kit_graft(&refuse_buf, &bad_twin.kiosk, &report), EVGRAFT_ENTRY_CHANGED);
    CHECK(test, strcmp(report.name, "desk.ask") == 0);
    CHECK(test, evgraft_kit_untouched(&refuse_buf));
}

static ev_entry stray;
static ev_field stray_fields[2];

static void refer_to_stray(uint32_t place) {
    evgraft_twin_copy(&bad_twin);
    memcpy(stray_fields, bad_twin.ask_fields, sizeof stray_fields);
    stray = bad_twin.ask_entry;
    stray.fields = stray_fields;
    if (place == 0) bad_twin.kiosk_inputs[0].entry = &stray;
    if (place == 1) bad_twin.kiosk_outlets[0].entry = &stray;
    if (place == 2) bad_twin.desk_handlers[0].entry = &stray;
    if (place == 3) bad_twin.desk_ask_emits[0].entry = &stray;
    if (place == 4) bad_twin.desk_folds[0].entry = &stray;
    if (place == 5) bad_twin.desk_slots[0] = &stray;
}

static void t_a_reference_to_an_entry_of_no_catalog_is_checked(ctest_t *test) {
    enum { PLACES = 6, ODD_OFFSET = 3 };
    evgraft_report report;
    for (uint32_t place = 0; place < PLACES; place++) {
        refer_to_stray(place);
        stray_fields[1].scalar = EV_U64;
        CHECK_EQ_I64(test, evgraft_kit_graft(&refuse_buf, &bad_twin.kiosk, &report), EVGRAFT_ENTRY_CHANGED);
        CHECK(test, strcmp(report.name, "desk.ask") == 0);
        refer_to_stray(place);
        stray_fields[0].offset = ODD_OFFSET;
        CHECK_EQ_I64(test, evgraft_kit_graft(&refuse_buf, &bad_twin.kiosk, &report), EVGRAFT_CATALOG_LAYOUT);
        CHECK(test, evgraft_kit_untouched(&refuse_buf));
    }
}

static void t_a_table_without_states_gets_them_from_the_caller(ctest_t *test) {
    static const unsigned char no_events[GRAFT_DESK_STATE_BYTES] = {0};
    evgraft_report greport;
    evwire_report wreport;
    const ev_system *systems[2] = {&evgraft_twin_bundle.kiosk, &evgraft_app_tally};
    ev_application app = {.name = "demo", .systems = systems, .system_count = 2,
                          .routes = evgraft_app_routes, .route_count = 3};
    CHECK_EQ_I64(test, evgraft_kit_build_plan(&refuse_plan, &app, &wreport), EVPLAN_WIRING);
    CHECK_EQ_I64(test, wreport.finding, EVWIRE_ARG);
    CHECK_EQ_I64(test, evgraft_kit_graft_twin(&refuse_buf, &greport), EVGRAFT_OK);
    CHECK(test, refuse_buf.system.subsystems[0].instances[0].state != NULL);
    CHECK(test, (unsigned char *)refuse_buf.system.subsystems[0].instances[0].state >= refuse_buf.state);
    CHECK(test, refuse_buf.system.subsystems[0].instances[1].state != NULL);
    CHECK(test, refuse_buf.system.shared[0].state != NULL);
    CHECK(test, memcmp(refuse_buf.system.subsystems[0].instances[0].state, no_events, sizeof no_events) == 0);
    CHECK(test, memcmp(refuse_buf.system.subsystems[0].instances[1].state, evgraft_app_roll_initial,
                       GRAFT_ROLL_STATE_BYTES) == 0);
    systems[0] = &refuse_buf.system;
    CHECK_EQ_I64(test, evgraft_kit_build_plan(&refuse_plan, &app, &wreport), EVPLAN_OK);
}

static void t_foreign_state_and_catalog_refusals_leave_caller_unchanged(ctest_t *test) {
    unsigned char fake_state[GRAFT_DESK_STATE_BYTES] = {0};
    evgraft_report report;
    evgraft_twin_copy(&bad_twin);
    bad_twin.kiosk_instances[0].state = fake_state;
    CHECK_EQ_I64(test, evgraft_kit_graft(&refuse_buf, &bad_twin.kiosk, &report), EVGRAFT_STATE_GIVEN);
    CHECK(test, evgraft_kit_untouched(&refuse_buf));
    evgraft_twin_copy(&bad_twin);
    bad_twin.desk_catalog.entry_count = 3;
    CHECK_EQ_I64(test, evgraft_kit_graft(&refuse_buf, &bad_twin.kiosk, &report), EVGRAFT_CATALOG_SHORT);
    CHECK(test, strcmp(report.name, "kiosk.desk") == 0);
    CHECK(test, evgraft_kit_untouched(&refuse_buf));
    evgraft_twin_copy(&bad_twin);
    bad_twin.desk_entries[1] = &bad_twin.answer_entry;
    bad_twin.desk_entries[2] = &bad_twin.waiting_entry;
    CHECK_EQ_I64(test, evgraft_kit_graft(&refuse_buf, &bad_twin.kiosk, &report), EVGRAFT_CATALOG_MISMATCH);
    CHECK(test, evgraft_kit_untouched(&refuse_buf));
}

static void t_memory_arg_and_layout_refusals_leave_caller_unchanged(ctest_t *test) {
    evgraft_need_args nargs = {.foreign = &evgraft_twin_bundle.kiosk, .apps = evgraft_app_systems, .app_count = 2};
    evgraft_need_bytes need;
    evgraft_report report;
    evgraft_args args;
    CHECK_EQ_I64(test, evgraft_need(&nargs, &need, &report), EVGRAFT_OK);
    evgraft_kit_fill(&refuse_buf);
    args = (evgraft_args){.foreign = &evgraft_twin_bundle.kiosk, .apps = evgraft_app_systems, .app_count = 2,
                          .table_mem = refuse_buf.table, .table_bytes = need.table_bytes - 1,
                          .state_mem = refuse_buf.state, .state_bytes = need.state_bytes};
    CHECK_EQ_I64(test, evgraft_graft(&refuse_buf.system, &args, &report), EVGRAFT_MEMORY);
    CHECK(test, evgraft_kit_untouched(&refuse_buf));
    args.table_bytes = need.table_bytes;
    args.state_bytes = need.state_bytes - 1;
    CHECK_EQ_I64(test, evgraft_graft(&refuse_buf.system, &args, &report), EVGRAFT_MEMORY);
    CHECK(test, evgraft_kit_untouched(&refuse_buf));
    CHECK_EQ_I64(test, evgraft_graft(NULL, &args, &report), EVGRAFT_ARG);
    evgraft_twin_copy(&bad_twin);
    bad_twin.ask_fields[0].offset = 3;
    CHECK_EQ_I64(test, evgraft_kit_graft(&refuse_buf, &bad_twin.kiosk, &report), EVGRAFT_CATALOG_LAYOUT);
    CHECK(test, evgraft_kit_untouched(&refuse_buf));
}

static size_t expected_twin_table_bytes(const evgraft_need_bytes *need) {
    size_t sum = evgraft_kit_align8(sizeof(ev_subsystem)) + evgraft_kit_align8(sizeof(ev_instance)) +
                 evgraft_kit_align8(sizeof(ev_kind_ref)) + evgraft_kit_align8(sizeof(ev_kind_ref)) +
                 evgraft_kit_align8(2 * sizeof(ev_instance));
    sum += evgraft_kit_align8(sizeof(ev_catalog)) + evgraft_kit_align8(4 * sizeof(const ev_entry *)) +
           evgraft_kit_align8(sizeof(const ev_catalog *));
    sum += evgraft_kit_align8(sizeof(ev_catalog)) + evgraft_kit_align8(sizeof(const ev_entry *));
    sum += evgraft_kit_align8(sizeof(ev_catalog)) + evgraft_kit_align8(3 * sizeof(const ev_entry *));
    sum += evgraft_kit_align8(GRAFT_ROLL_STATE_BYTES) + evgraft_kit_align8(sizeof(ev_bind));
    sum += evgraft_kit_align8(sizeof(ev_module)) + evgraft_kit_align8(2 * sizeof(ev_handler)) +
           evgraft_kit_align8(2 * sizeof(ev_emit)) + evgraft_kit_align8(sizeof(ev_emit)) +
           evgraft_kit_align8(sizeof(ev_read)) + evgraft_kit_align8(sizeof(ev_selector)) +
           evgraft_kit_align8(4 * sizeof(ev_fold)) + evgraft_kit_align8(7 * sizeof(const ev_entry *));
    sum += evgraft_kit_align8(sizeof(ev_module)) + evgraft_kit_align8(sizeof(ev_selector)) +
           evgraft_kit_align8(sizeof(ev_fold)) + evgraft_kit_align8(sizeof(const ev_entry *));
    sum += evgraft_kit_align8(sizeof(ev_module)) + evgraft_kit_align8(sizeof(ev_selector)) +
           evgraft_kit_align8(sizeof(ev_fold));
    sum += evgraft_kit_align8(need->entry_refs * 2 * sizeof(const void *)) +
           evgraft_kit_align8(need->instances * 2 * sizeof(const void *)) +
           evgraft_kit_align8(need->catalogs * 2 * sizeof(const void *));
    return sum;
}

static void t_evgraft_need_matches_the_formula(ctest_t *test) {
    evgraft_need_args nargs = {.foreign = &evgraft_twin_bundle.kiosk, .apps = evgraft_app_systems, .app_count = 2};
    evgraft_need_bytes need;
    evgraft_report report;
    CHECK_EQ_I64(test, evgraft_need(&nargs, &need, &report), EVGRAFT_OK);
    CHECK_EQ_U64(test, need.catalogs, 3);
    CHECK_EQ_U64(test, need.entry_refs, 29);
    CHECK_EQ_U64(test, need.instances, 3);
    CHECK_EQ_U64(test, need.new_entries, 0);
    CHECK_EQ_U64(test, need.state_bytes, GRAFT_DESK_STATE_BYTES + GRAFT_ROLL_STATE_BYTES + GRAFT_BOOK_STATE_BYTES);
    CHECK_EQ_U64(test, need.table_bytes, expected_twin_table_bytes(&need));
}

static void t_a_new_entry_costs_its_rows_a_pointer_and_a_map_pair(ctest_t *test) {
    evgraft_need_args nargs = {.foreign = &evgraft_twin_bundle.kiosk, .apps = evgraft_app_systems, .app_count = 2};
    evgraft_need_bytes need;
    evgraft_need_bytes more;
    evgraft_report report;
    CHECK_EQ_I64(test, evgraft_need(&nargs, &need, &report), EVGRAFT_OK);
    evgraft_twin_grow(&grown);
    nargs.foreign = &grown.base.kiosk;
    CHECK_EQ_I64(test, evgraft_need(&nargs, &more, &report), EVGRAFT_OK);
    CHECK_EQ_U64(test, more.new_entries, 1);
    CHECK_EQ_U64(test, more.entry_refs, 30);
    CHECK_EQ_U64(test, more.table_bytes - need.table_bytes,
                 evgraft_kit_align8(sizeof(ev_entry)) + evgraft_kit_align8(3 * sizeof(ev_field)) +
                     evgraft_kit_align8(sizeof(ev_field)) + 8 + 16);
}

static void t_report_null_returns_arg_and_memory_codes(ctest_t *test) {
    evgraft_need_args nargs = {.foreign = &evgraft_twin_bundle.kiosk, .apps = evgraft_app_systems, .app_count = 2};
    evgraft_need_bytes need;
    evgraft_report report;
    evgraft_args args;
    CHECK_EQ_I64(test, evgraft_need(&nargs, &need, &report), EVGRAFT_OK);
    evgraft_kit_fill(&refuse_buf);
    args = (evgraft_args){.foreign = &evgraft_twin_bundle.kiosk, .apps = evgraft_app_systems, .app_count = 2,
                          .table_mem = NULL, .table_bytes = need.table_bytes,
                          .state_mem = refuse_buf.state, .state_bytes = need.state_bytes};
    CHECK_EQ_I64(test, evgraft_graft(&refuse_buf.system, &args, NULL), EVGRAFT_ARG);
    args.table_mem = refuse_buf.table + 1;
    CHECK_EQ_I64(test, evgraft_graft(&refuse_buf.system, &args, NULL), EVGRAFT_ARG);
    args.table_mem = refuse_buf.table;
    args.state_mem = NULL;
    CHECK_EQ_I64(test, evgraft_graft(&refuse_buf.system, &args, NULL), EVGRAFT_ARG);
    args.state_mem = refuse_buf.state + 1;
    CHECK_EQ_I64(test, evgraft_graft(&refuse_buf.system, &args, NULL), EVGRAFT_ARG);
    args.state_mem = refuse_buf.state;
    args.table_bytes = need.table_bytes - 1;
    CHECK_EQ_I64(test, evgraft_graft(&refuse_buf.system, &args, NULL), EVGRAFT_MEMORY);
    args.table_bytes = need.table_bytes;
    args.state_bytes = need.state_bytes - 1;
    CHECK_EQ_I64(test, evgraft_graft(&refuse_buf.system, &args, NULL), EVGRAFT_MEMORY);
    CHECK(test, evgraft_kit_untouched(&refuse_buf));
}

static size_t expected_shared_lib_bytes(const evgraft_need_bytes *need) {
    size_t sum = evgraft_kit_align8(2 * sizeof(ev_subsystem));
    sum += 2 * (evgraft_kit_align8(sizeof(ev_catalog)) + evgraft_kit_align8(sizeof(const ev_entry *)) +
                evgraft_kit_align8(sizeof(const ev_catalog *)));
    sum += evgraft_kit_align8(sizeof(ev_catalog)) + evgraft_kit_align8(sizeof(const ev_entry *));
    sum += evgraft_kit_align8(need->entry_refs * 2 * sizeof(const void *)) +
           evgraft_kit_align8(need->catalogs * 2 * sizeof(const void *));
    return sum;
}

static void check_shared_lib_graft(ctest_t *test, const ev_system *sys, const evgraft_need_bytes *need) {
    evgraft_report report;
    evgraft_args args = {.foreign = sys, .apps = evgraft_app_systems, .app_count = 2,
                         .table_mem = refuse_buf.table, .table_bytes = need->table_bytes - 1,
                         .state_mem = refuse_buf.state, .state_bytes = 0};
    evgraft_kit_fill(&refuse_buf);
    CHECK_EQ_I64(test, evgraft_graft(&refuse_buf.system, &args, &report), EVGRAFT_MEMORY);
    args.table_bytes = need->table_bytes;
    CHECK_EQ_I64(test, evgraft_graft(&refuse_buf.system, &args, &report), EVGRAFT_OK);
    CHECK(test, refuse_buf.system.subsystems[0].catalog->libraries[0] ==
                    refuse_buf.system.subsystems[1].catalog->libraries[0]);
}

static void t_shared_library_catalog_is_counted_once(ctest_t *test) {
    static const ev_catalog *const libs[1] = {&evgraft_twin_bundle.roll_lib};
    static const ev_entry *const ents[1] = {&evgraft_twin_bundle.roll_entry};
    static const ev_catalog cat_a = {.name = "kiosk.alpha", .scope = 1, .entries = ents, .entry_count = 1,
                                     .libraries = libs, .library_count = 1};
    static const ev_catalog cat_b = {.name = "kiosk.beta", .scope = 2, .entries = ents, .entry_count = 1,
                                     .libraries = libs, .library_count = 1};
    static const ev_subsystem subs[2] = {
        {.name = "alpha", .catalog = &cat_a, .instances = NULL, .instance_count = 0},
        {.name = "beta", .catalog = &cat_b, .instances = NULL, .instance_count = 0},
    };
    static const ev_system shared_lib_sys = {.name = "sharedlib", .subsystems = subs, .subsystem_count = 2};
    evgraft_need_args nargs = {.foreign = &shared_lib_sys, .apps = evgraft_app_systems, .app_count = 2};
    evgraft_need_bytes need;
    evgraft_report report;
    CHECK_EQ_I64(test, evgraft_need(&nargs, &need, &report), EVGRAFT_OK);
    CHECK_EQ_U64(test, need.catalogs, 3);
    CHECK_EQ_U64(test, need.entry_refs, 3);
    CHECK_EQ_U64(test, need.new_entries, 0);
    CHECK_EQ_U64(test, need.table_bytes, expected_shared_lib_bytes(&need));
    check_shared_lib_graft(test, &shared_lib_sys, &need);
}

CTEST_SUITE("evgraft_refuse",
            {"another_layout_with_the_same_name_is_refused", t_another_layout_with_the_same_name_is_refused},
            {"a_reference_to_an_entry_of_no_catalog_is_checked", t_a_reference_to_an_entry_of_no_catalog_is_checked},
            {"a_table_without_states_gets_them_from_the_caller", t_a_table_without_states_gets_them_from_the_caller},
            {"foreign_state_and_catalog_refusals_leave_caller_unchanged",
             t_foreign_state_and_catalog_refusals_leave_caller_unchanged},
            {"memory_arg_and_layout_refusals_leave_caller_unchanged",
             t_memory_arg_and_layout_refusals_leave_caller_unchanged},
            {"evgraft_need_matches_the_formula", t_evgraft_need_matches_the_formula},
            {"a_new_entry_costs_its_rows_a_pointer_and_a_map_pair",
             t_a_new_entry_costs_its_rows_a_pointer_and_a_map_pair},
            {"report_null_returns_arg_and_memory_codes", t_report_null_returns_arg_and_memory_codes},
            {"shared_library_catalog_is_counted_once", t_shared_library_catalog_is_counted_once})
