#include <stdint.h>
#include <string.h>

#include "apps/desk/app/desk_app.h"
#include "ctest/ctest.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/desk/system/desk_system.h"

static _Alignas(8) evplan_kind wiring_kinds[DESK_APP_PLAN_KINDS];
static _Alignas(8) evplan_ref wiring_refs[DESK_APP_PLAN_REFS];
static _Alignas(8) evplan_instance wiring_instances[DESK_APP_PLAN_INSTANCES];
static evplan wiring_plan;
static evwire_report wiring_report;
static desk_app wiring_app;
static desk_app_memory wiring_memory;
static desk_app_queued wiring_out;

static bool desk_app_build_plan(void) {
    evplan_args args = {
        .application = &desk_application,
        .mode = EVWIRE_STRICT,
        .tables = {
            .kinds = wiring_kinds, .kind_cap = DESK_APP_PLAN_KINDS,
            .refs = wiring_refs, .ref_cap = DESK_APP_PLAN_REFS,
            .instances = wiring_instances, .instance_cap = DESK_APP_PLAN_INSTANCES,
        },
    };
    return evplan_build(&wiring_plan, &args, &wiring_report) == EVPLAN_OK;
}

static bool desk_app_has_ref(const ev_kind_ref *refs, uint16_t count, uint16_t kind) {
    for (uint16_t idx = 0u; idx < count; idx++) {
        if (refs[idx].kind == kind) return true;
    }
    return false;
}

static void t_desk_app_plan_builds_strict_with_one_system(ctest_t *test) {
    evplan_counts needed = {0};
    CHECK(test, evplan_need(&desk_application, &needed));
    CHECK(test, needed.kinds <= DESK_APP_PLAN_KINDS);
    CHECK(test, needed.refs <= DESK_APP_PLAN_REFS);
    CHECK(test, needed.instances <= DESK_APP_PLAN_INSTANCES);
    CHECK(test, desk_app_build_plan());
    CHECK_EQ_U64(test, desk_application.system_count, 1u);
    CHECK_EQ_U64(test, desk_application.route_count, 0u);
    CHECK_EQ_STR(test, desk_application.systems[0]->name, "desk");
}

static bool desk_wiring_has_bridge_outlet(uint16_t outlet_kind) {
    for (size_t idx = 0u; idx < DESK_APP_BRIDGE_COUNT; idx++) {
        if (desk_app_bridge_table[idx].outlet_kind == outlet_kind) return true;
    }
    return false;
}

static bool desk_wiring_is_work_guest_outlet(const ev_kind_ref *ref) {
    return ref != NULL && ref->entry != NULL && ref->entry->name != NULL &&
           strncmp(ref->entry->name, "work.guest_", 11u) == 0;
}

static const char *desk_wiring_catalog_name(uint16_t kind) {
    uint16_t scope = kind / EV_SCOPE_KINDS;
    uint16_t offset = kind % EV_SCOPE_KINDS;
    for (uint16_t idx = 0u; idx < desk_system.subsystem_count; idx++) {
        const ev_catalog *catalog = desk_system.subsystems[idx].catalog;
        if (catalog != NULL && catalog->scope == scope && offset < catalog->entry_count &&
            catalog->entries[offset] != NULL && catalog->entries[offset]->name != NULL) {
            return catalog->entries[offset]->name;
        }
    }
    return "unknown_kind";
}

static void desk_wiring_check_outlets_bridged(ctest_t *test) {
    for (uint16_t idx = 0u; idx < desk_system.outlet_count; idx++) {
        const ev_kind_ref *ref = &desk_system.outlets[idx];
        if (desk_wiring_is_work_guest_outlet(ref)) {
            bool bridged = desk_wiring_has_bridge_outlet(ref->kind);
            CHECK_EQ_STR(test, bridged ? ref->entry->name : "missing_bridge_line", ref->entry->name);
        }
    }
}

static void desk_wiring_check_rows_declared(ctest_t *test) {
    for (size_t idx = 0u; idx < DESK_APP_BRIDGE_COUNT; idx++) {
        const desk_app_bridge_row *row = &desk_app_bridge_table[idx];
        bool has_out = desk_app_has_ref(desk_system.outlets, desk_system.outlet_count, row->outlet_kind);
        bool has_in = desk_app_has_ref(desk_system.inputs, desk_system.input_count, row->input_kind);
        const char *out_name = desk_wiring_catalog_name(row->outlet_kind);
        const char *in_name = desk_wiring_catalog_name(row->input_kind);
        CHECK_EQ_STR(test, has_out ? out_name : "missing_system_outlet", out_name);
        CHECK_EQ_STR(test, has_in ? in_name : "missing_system_input", in_name);
        CHECK_EQ_U64(test, has_out ? 0u : row->outlet_kind, 0u);
        CHECK_EQ_U64(test, has_in ? 0u : row->input_kind, 0u);
    }
}

static void t_desk_app_bridge_table_matches_system_ports(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof desk_app_bridge_table / sizeof desk_app_bridge_table[0], 16u);
    for (size_t idx = 0u; idx < DESK_APP_BRIDGE_COUNT; idx++) {
        const desk_app_bridge_row *row = &desk_app_bridge_table[idx];
        CHECK(test, desk_app_has_ref(desk_system.outlets, desk_system.outlet_count, row->outlet_kind));
        CHECK(test, desk_app_has_ref(desk_system.inputs, desk_system.input_count, row->input_kind));
        CHECK(test, !desk_app_is_external_input(row->input_kind) ||
                     row->input_kind == GUEST_CONSOLE_LANDMARK_CHECKED);
    }
}

static void t_desk_app_bridge_complete_for_work_guest_outlets(ctest_t *test) {
    desk_wiring_check_outlets_bridged(test);
    desk_wiring_check_rows_declared(test);
}

static void t_desk_app_guest_input_intents_unreachable(ctest_t *test) {
    static const uint16_t blocked[28] = {
        GUEST_INPUT_MOVE_WANTED, GUEST_INPUT_CLICK_WANTED, GUEST_INPUT_TYPE_WANTED,
        GUEST_INPUT_KEY_WANTED, GUEST_INPUT_RUN_STARTED, GUEST_SCREEN_WANTED,
        GUEST_INPUT_SENT, GUEST_INPUT_FAILED, GUEST_SCREEN_CAPTURED, GUEST_SCREEN_FAILED,
        GUEST_CONSOLE_PROBED, GUEST_MONITOR_UP, GUEST_MONITOR_DOWN, GUEST_VM_EVENT,
        GUEST_INPUT_DONE, GUEST_CLOCK_TICK, WORK_GUEST_INPUT_REFUSED,
        WORK_GUEST_SCREEN_FRAME, WORK_GUEST_SCREEN_REFUSED, WORK_GUEST_CONSOLE_LOCKED,
        WORK_GUEST_INPUT_DONE, WORK_GUEST_MONITOR_DOWN, WORK_GUEST_VM_EVENT,
        WORK_OUTCALL_ANSWERED, WORK_IO_BLOB_STORED, WORK_CLOCK_TICK, WORK_TICK,
        GUEST_CONSOLE_TICK,
    };
    unsigned char zeros[64] = {0};
    memset(&wiring_app, 0, sizeof wiring_app);
    wiring_app.open = 1u;
    CHECK_EQ_I64(test, desk_app_push_input(&wiring_app, GUEST_INPUT_MOVE_WANTED, zeros, 16u), DESK_APP_E_FORBIDDEN);
    CHECK_EQ_I64(test, desk_app_push_input(&wiring_app, GUEST_INPUT_CLICK_WANTED, zeros, 16u), DESK_APP_E_FORBIDDEN);
    CHECK_EQ_I64(test, desk_app_push_input(&wiring_app, GUEST_INPUT_TYPE_WANTED, zeros, 8u), DESK_APP_E_FORBIDDEN);
    CHECK_EQ_I64(test, desk_app_push_input(&wiring_app, GUEST_INPUT_KEY_WANTED, zeros, 8u), DESK_APP_E_FORBIDDEN);
    CHECK_EQ_U64(test, wiring_app.counts.forbidden_inputs, 4u);
    for (size_t idx = 0u; idx < 28u; idx++) {
        CHECK(test, !desk_app_is_external_input(blocked[idx]));
    }
    CHECK(test, desk_app_is_external_input(WORK_VERIFY_TIMEOUT_SET));
    CHECK(test, desk_app_is_external_input(WORK_MEDIA_DIR_SET));
    CHECK(test, !desk_app_is_external_input(GUEST_INPUT_BLOB_TYPE_WANTED));
    CHECK(test, !desk_app_is_external_input(WORK_MEDIA_STAGED));
}

static void t_desk_app_bridge_translates_move_to_input_move(ctest_t *test) {
    work_guest_move_wanted move = {.pos_x = 400u, .pos_y = 300u, .site_id = 2u};
    CHECK(test, desk_app_translate_bridge(WORK_GUEST_MOVE_WANTED, (const unsigned char *)&move,
                                          sizeof move, &wiring_out));
    CHECK_EQ_U64(test, wiring_out.kind, GUEST_INPUT_MOVE_WANTED);
    CHECK_EQ_U64(test, wiring_out.len, 16u);
    CHECK_EQ_MEM(test, wiring_out.payload, wiring_out.len, &move, sizeof move);
}

static void t_desk_app_bridge_translates_run_started_and_copies_others(ctest_t *test) {
    work_run_started started = {0};
    guest_input_click_wanted click = {.pos_x = 120u, .pos_y = 240u, .site_id = 3u, .button = 1u, .flags = 0u};
    guest_input_run_started gstart = {0};
    started.run_id = 9u;
    started.site_id = 4u;
    CHECK(test, desk_app_translate_bridge(WORK_RUN_STARTED, (const unsigned char *)&started,
                                          sizeof started, &wiring_out));
    CHECK_EQ_U64(test, wiring_out.kind, GUEST_INPUT_RUN_STARTED);
    CHECK_EQ_U64(test, wiring_out.len, 16u);
    memcpy(&gstart, wiring_out.payload, sizeof gstart);
    CHECK_EQ_U64(test, gstart.run_id, 9u);
    CHECK_EQ_U64(test, gstart.site_id, 4u);
    CHECK(test, desk_app_translate_bridge(WORK_GUEST_CLICK_WANTED, (const unsigned char *)&click,
                                          sizeof click, &wiring_out));
    CHECK_EQ_U64(test, wiring_out.kind, GUEST_INPUT_CLICK_WANTED);
    CHECK_EQ_MEM(test, wiring_out.payload, wiring_out.len, &click, sizeof click);
    CHECK(test, !desk_app_translate_bridge(WORK_RUN_STARTED, (const unsigned char *)&started, 4u, &wiring_out));
    CHECK(test, !desk_app_translate_bridge(GUEST_DRIVER_KEY, (const unsigned char *)&click, 8u, &wiring_out));
}

static void t_desk_app_bridge_translates_landmark_pair(ctest_t *test) {
    guest_console_landmark_wanted wanted = {.check_id = 9u, .landmark_code = 4u, .site_id = 3u};
    work_guest_landmark_checked checked = {.check_id = 9u, .site_id = 3u, .passed = 1u};
    memcpy(wanted.playbook_hash, "abc", 3u);
    CHECK(test, desk_app_translate_bridge(GUEST_CONSOLE_LANDMARK_WANTED,
                                          (const unsigned char *)&wanted, sizeof wanted, &wiring_out));
    CHECK_EQ_U64(test, wiring_out.kind, WORK_GUEST_LANDMARK_WANTED);
    CHECK_EQ_MEM(test, wiring_out.payload, wiring_out.len, &wanted, sizeof wanted);
    CHECK(test, desk_app_translate_bridge(WORK_GUEST_LANDMARK_CHECKED,
                                          (const unsigned char *)&checked, sizeof checked, &wiring_out));
    CHECK_EQ_U64(test, wiring_out.kind, GUEST_CONSOLE_LANDMARK_CHECKED);
    CHECK_EQ_MEM(test, wiring_out.payload, wiring_out.len, &checked, sizeof checked);
}

static void t_desk_app_https_row_wires_the_header_pair_from_the_catalog(ctest_t *test) {
    drv_binding bindings[DESK_APP_LOOP_BINDINGS_MOST];
    uint16_t count;
    bool found = false;
    memset(&wiring_app, 0, sizeof wiring_app);
    wiring_app.memory = &wiring_memory;
    wiring_app.https_row = desk_app_https_row();
    CHECK_EQ_U64(test, wiring_app.https_row.answered_kind, WORK_OUTCALL_ANSWERED);
    CHECK_EQ_U64(test, wiring_app.https_row.stored_kind, WORK_IO_BLOB_STORED);
    CHECK_EQ_U64(test, wiring_app.https_row.header_request_kind, WORK_OUTCALL_REQUEST_HEADERS);
    CHECK_EQ_U64(test, wiring_app.https_row.header_answered_kind, WORK_OUTCALL_ANSWERED_HEADERS);
    CHECK_EQ_U64(test, wiring_app.https_row.blob_request_kind, 8271u);
    CHECK_EQ_U64(test, wiring_app.https_row.blob_answered_kind, 8272u);
    count = desk_app_fill_bindings(&wiring_app, bindings);
    for (uint16_t idx = 0u; idx < count; idx++) {
        if (bindings[idx].kind == WORK_OUTCALL_REQUEST_HEADERS && bindings[idx].driver == 2u) found = true;
    }
    CHECK(test, found);
}

static void t_desk_app_framecheck_wanted_binds_to_driver(ctest_t *test) {
    drv_binding bindings[DESK_APP_LOOP_BINDINGS_MOST];
    uint16_t count;
    bool wanted_found = false;
    bool done_found = false;
    memset(&wiring_app, 0, sizeof wiring_app);
    wiring_app.memory = &wiring_memory;
    CHECK_EQ_U64(test, desk_app_kind_of(&framecheck_wanted_entry), WORK_FRAMECHECK_WANTED);
    CHECK_EQ_U64(test, desk_app_kind_of(&framecheck_done_entry), WORK_FRAMECHECK_DONE);
    CHECK(test, desk_app_is_external_input(WORK_FRAMECHECK_WANTED));
    count = desk_app_fill_bindings(&wiring_app, bindings);
    for (uint16_t idx = 0u; idx < count; idx++) {
        if (bindings[idx].kind == WORK_FRAMECHECK_WANTED) {
            wanted_found = true;
            CHECK_EQ_U64(test, bindings[idx].driver, 3u);
        }
        if (bindings[idx].kind == WORK_FRAMECHECK_DONE) done_found = true;
    }
    CHECK(test, wanted_found);
    CHECK(test, !done_found);
}

static bool wiring_binds(uint16_t kind, uint8_t driver) {
    drv_binding bindings[DESK_APP_LOOP_BINDINGS_MOST];
    uint16_t count = desk_app_fill_bindings(&wiring_app, bindings);
    for (uint16_t idx = 0u; idx < count; idx++) {
        if (bindings[idx].kind == kind) return bindings[idx].driver == driver;
    }
    return false;
}

static void t_desk_app_page_questions_need_a_reader(ctest_t *test) {
    memset(&wiring_app, 0, sizeof wiring_app);
    wiring_app.memory = &wiring_memory;
    CHECK(test, desk_app_is_external_input(WORK_PAGE_PLAN_LOADED));
    CHECK(test, !desk_app_is_external_input(WORK_PAGE_ANSWERED));
    CHECK(test, !wiring_binds(WORK_PAGE_ASKED, 4u));
    wiring_memory.pages.ready = true;
    CHECK(test, wiring_binds(WORK_PAGE_ASKED, 4u));
    CHECK(test, wiring_binds(WORK_PAGE_STOPPED, 4u));
    wiring_memory.pages.ready = false;
}

static void t_desk_app_secret_names_list_exactly_two(ctest_t *test) {
    core_str_t names[4] = {0};
    memset(&wiring_app, 0, sizeof wiring_app);
    memcpy(wiring_app.club_secret, "DESK_CLUB_TOKEN", 15u);
    wiring_app.club_secret_len = 15u;
    memcpy(wiring_app.verifier_secret, "DESK_VERIFIER_KEY", 17u);
    wiring_app.verifier_secret_len = 17u;
    CHECK_EQ_U64(test, desk_app_secret_names(&wiring_app, names, 1u), 0u);
    CHECK_EQ_U64(test, desk_app_secret_names(&wiring_app, names, 4u), 2u);
    CHECK_EQ_MEM(test, names[0].ptr, names[0].len, "DESK_CLUB_TOKEN", 15u);
    CHECK_EQ_MEM(test, names[1].ptr, names[1].len, "DESK_VERIFIER_KEY", 17u);
    CHECK(test, desk_app_secret_name_ok(core_str_from_cstr("DESK_CLUB_TOKEN")));
    CHECK(test, !desk_app_secret_name_ok(core_str_from_cstr("")));
    CHECK(test, !desk_app_secret_name_ok(core_str_from_cstr("bad space")));
}

CTEST_SUITE("desk_wiring",
            {"desk_app_plan_builds_strict_with_one_system", t_desk_app_plan_builds_strict_with_one_system},
            {"desk_app_bridge_table_matches_system_ports", t_desk_app_bridge_table_matches_system_ports},
            {"desk_app_bridge_complete_for_work_guest_outlets",
             t_desk_app_bridge_complete_for_work_guest_outlets},
            {"desk_app_guest_input_intents_unreachable", t_desk_app_guest_input_intents_unreachable},
            {"desk_app_bridge_translates_move_to_input_move",
             t_desk_app_bridge_translates_move_to_input_move},
            {"desk_app_bridge_translates_run_started_and_copies_others",
             t_desk_app_bridge_translates_run_started_and_copies_others},
            {"desk_app_bridge_translates_landmark_pair", t_desk_app_bridge_translates_landmark_pair},
            {"desk_app_https_row_wires_the_header_pair_from_the_catalog",
             t_desk_app_https_row_wires_the_header_pair_from_the_catalog},
            {"desk_app_framecheck_wanted_binds_to_driver", t_desk_app_framecheck_wanted_binds_to_driver},
            {"desk_app_page_questions_need_a_reader", t_desk_app_page_questions_need_a_reader},
            {"desk_app_secret_names_list_exactly_two", t_desk_app_secret_names_list_exactly_two})
