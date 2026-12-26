#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evgraft/tests/evgraft_demo_app.h"
#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"
#include "lib/rt/evgraft/tests/evgraft_kit.h"

static evgraft_kit_buf limit_buf;
static evgraft_twin_data bad_limit_twin;

static void check_refused_limit(ctest_t *test, const ev_system *sys) {
    evgraft_need_args nargs = {.foreign = sys, .apps = evgraft_app_systems, .app_count = 2};
    evgraft_need_bytes need;
    evgraft_report report;
    evgraft_drop_report dreport;
    evgraft_range range = {.base = &bad_limit_twin, .bytes = sizeof bad_limit_twin};
    evgraft_args args = {.foreign = sys, .apps = evgraft_app_systems, .app_count = 2,
                         .table_mem = limit_buf.table, .table_bytes = sizeof limit_buf.table,
                         .state_mem = limit_buf.state, .state_bytes = sizeof limit_buf.state};
    evgraft_kit_fill(&limit_buf);
    CHECK_EQ_I64(test, evgraft_need(&nargs, &need, &report), EVGRAFT_LIMIT);
    CHECK_EQ_I64(test, evgraft_graft(&limit_buf.system, &args, &report), EVGRAFT_LIMIT);
    CHECK(test, evgraft_kit_untouched(&limit_buf));
    CHECK_EQ_I64(test, evgraft_drop(sys, &range, &dreport), EVGRAFT_LIMIT);
}

static void t_a_count_beyond_the_limit_is_refused_before_it_is_used(ctest_t *test) {
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.kiosk.subsystems = NULL;
    bad_limit_twin.kiosk.subsystem_count = EV_MAX_SUBSYSTEMS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.kiosk.shared = NULL;
    bad_limit_twin.kiosk.shared_count = EV_MAX_SHARED + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.kiosk.inputs = NULL;
    bad_limit_twin.kiosk.input_count = EV_MAX_INPUTS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.kiosk.outlets = NULL;
    bad_limit_twin.kiosk.outlet_count = EV_MAX_OUTLETS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.kiosk_subs[0].instances = NULL;
    bad_limit_twin.kiosk_subs[0].instance_count = EV_MAX_INSTANCES + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.desk_catalog.entries = NULL;
    bad_limit_twin.desk_catalog.entry_count = EV_MAX_ENTRIES + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
}

static void t_module_and_entry_counts_beyond_limit_are_refused(ctest_t *test) {
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.desk_catalog.libraries = NULL;
    bad_limit_twin.desk_catalog.library_count = EV_MAX_LIBRARIES + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.ask_entry.fields = NULL;
    bad_limit_twin.ask_entry.field_count = EV_MAX_FIELDS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.kiosk_instances[0].binds = NULL;
    bad_limit_twin.kiosk_instances[0].bind_count = EV_MAX_BINDS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.desk_module.handlers = NULL;
    bad_limit_twin.desk_module.handler_count = EV_MAX_HANDLERS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.desk_module.reads = NULL;
    bad_limit_twin.desk_module.read_count = EV_MAX_READS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.desk_module.selectors = NULL;
    bad_limit_twin.desk_module.selector_count = EV_MAX_SELECTORS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
}

static void t_state_scratch_and_app_limits_are_refused(ctest_t *test) {
    evgraft_need_args nargs = {.foreign = &evgraft_twin_bundle.kiosk, .apps = NULL, .app_count = EV_MAX_SYSTEMS + 1};
    evgraft_need_bytes need;
    evgraft_report report;
    CHECK_EQ_I64(test, evgraft_need(&nargs, &need, &report), EVGRAFT_LIMIT);

    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.desk_module.slots = NULL;
    bad_limit_twin.desk_module.slot_count = EV_MAX_SLOTS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);

    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.kiosk_instances[0].state_bytes = EV_MAX_STATE_BYTES + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);

    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.desk_module.scratch_bytes = EV_MAX_SCRATCH_BYTES + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
}

static void t_state_bytes_at_limit_passes_bound_check(ctest_t *test) {
    evgraft_need_args nargs;
    evgraft_need_bytes need;
    evgraft_report report;
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.desk_module.state_bytes = EV_MAX_STATE_BYTES;
    bad_limit_twin.kiosk_instances[0].state_bytes = EV_MAX_STATE_BYTES;
    bad_limit_twin.kiosk_instances[0].initial = NULL;
    nargs = (evgraft_need_args){.foreign = &bad_limit_twin.kiosk, .apps = evgraft_app_systems, .app_count = 2};
    CHECK_EQ_I64(test, evgraft_need(&nargs, &need, &report), EVGRAFT_OK);
    CHECK_EQ_U64(test, need.state_bytes,
                 (size_t)EV_MAX_STATE_BYTES + GRAFT_ROLL_STATE_BYTES + GRAFT_BOOK_STATE_BYTES);
}

static void t_nested_entry_and_library_limits_are_refused(ctest_t *test) {
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.ask_entry.tail_fields = NULL;
    bad_limit_twin.ask_entry.tail_field_count = EV_MAX_FIELDS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.roll_lib.libraries = NULL;
    bad_limit_twin.roll_lib.library_count = EV_MAX_LIBRARIES + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.roll_lib.entries = NULL;
    bad_limit_twin.roll_lib.entry_count = EV_MAX_ENTRIES + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
}

static void t_handler_fold_module_limits_and_null_list_are_refused(ctest_t *test) {
    evgraft_need_args nargs;
    evgraft_need_bytes need;
    evgraft_report report;
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.desk_handlers[0].emits = NULL;
    bad_limit_twin.desk_handlers[0].emit_count = EV_MAX_EMITS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.desk_selectors[0].folds = NULL;
    bad_limit_twin.desk_selectors[0].fold_count = EV_MAX_FOLDS + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.desk_module.state_bytes = EV_MAX_STATE_BYTES + 1;
    check_refused_limit(test, &bad_limit_twin.kiosk);
    evgraft_twin_copy(&bad_limit_twin);
    bad_limit_twin.kiosk.subsystems = NULL;
    bad_limit_twin.kiosk.subsystem_count = 1;
    nargs = (evgraft_need_args){.foreign = &bad_limit_twin.kiosk, .apps = evgraft_app_systems, .app_count = 2};
    CHECK_EQ_I64(test, evgraft_need(&nargs, &need, &report), EVGRAFT_ARG);
}

CTEST_SUITE("evgraft_limit",
            {"a_count_beyond_the_limit_is_refused_before_it_is_used",
             t_a_count_beyond_the_limit_is_refused_before_it_is_used},
            {"module_and_entry_counts_beyond_limit_are_refused", t_module_and_entry_counts_beyond_limit_are_refused},
            {"state_scratch_and_app_limits_are_refused", t_state_scratch_and_app_limits_are_refused},
            {"state_bytes_at_limit_passes_bound_check", t_state_bytes_at_limit_passes_bound_check},
            {"nested_entry_and_library_limits_are_refused", t_nested_entry_and_library_limits_are_refused},
            {"handler_fold_module_limits_and_null_list_are_refused",
             t_handler_fold_module_limits_and_null_list_are_refused})
