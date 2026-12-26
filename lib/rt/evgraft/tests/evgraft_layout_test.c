#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evgraft/tests/evgraft_demo_app.h"
#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"
#include "lib/rt/evgraft/tests/evgraft_kit.h"

enum { LAYOUT_FIELD_CAP = 4 };

static evgraft_kit_buf layout_buf;
static evgraft_twin_data layout_twin;
static ev_entry changed_entry;
static ev_field changed_fields[LAYOUT_FIELD_CAP];

static const ev_entry *change_entry(const ev_entry *from) {
    if (from->field_count > LAYOUT_FIELD_CAP) return from;
    changed_entry = *from;
    memcpy(changed_fields, from->fields, from->field_count * sizeof *changed_fields);
    changed_fields[0].name = "renamed";
    changed_entry.fields = changed_fields;
    return &changed_entry;
}

static void check_twin_refused(ctest_t *test) {
    evgraft_report report;
    CHECK_EQ_I64(test, evgraft_kit_graft(&layout_buf, &layout_twin.kiosk, &report), EVGRAFT_ENTRY_CHANGED);
    CHECK_EQ_STR(test, report.name, changed_entry.name);
    CHECK(test, evgraft_kit_untouched(&layout_buf));
}

static void check_rows_refused(ctest_t *test, const ev_entry **const *rows, size_t count) {
    for (size_t idx = 0; idx < count; idx++) {
        evgraft_twin_copy(&layout_twin);
        *rows[idx] = change_entry(*rows[idx]);
        check_twin_refused(test);
    }
}

static void t_a_changed_layout_in_a_catalog_is_refused(ctest_t *test) {
    static const ev_entry **const rows[] = {&layout_twin.desk_entries[0], &layout_twin.desk_entries[1],
                                            &layout_twin.desk_entries[2]};
    check_rows_refused(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_changed_layout_in_a_library_is_refused(ctest_t *test) {
    evgraft_twin_copy(&layout_twin);
    layout_twin.desk_catalog.name = "second.desk";
    layout_twin.desk_catalog.entry_count = 3;
    layout_twin.roll_entries[0] = change_entry(&layout_twin.roll_entry);
    check_twin_refused(test);
}

static void t_a_changed_layout_in_the_foreign_catalog_is_refused(ctest_t *test) {
    static const ev_entry **const rows[] = {&layout_twin.foreign_entries[0], &layout_twin.foreign_entries[1],
                                            &layout_twin.foreign_entries[2]};
    check_rows_refused(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_changed_layout_in_an_input_is_refused(ctest_t *test) {
    static const ev_entry **const rows[] = {&layout_twin.kiosk_inputs[0].entry};
    check_rows_refused(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_changed_layout_in_an_outlet_is_refused(ctest_t *test) {
    static const ev_entry **const rows[] = {&layout_twin.kiosk_outlets[0].entry};
    check_rows_refused(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_changed_layout_in_a_handler_is_refused(ctest_t *test) {
    static const ev_entry **const rows[] = {&layout_twin.desk_handlers[0].entry, &layout_twin.desk_handlers[1].entry};
    check_rows_refused(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_changed_layout_in_an_emit_is_refused(ctest_t *test) {
    static const ev_entry **const rows[] = {&layout_twin.desk_ask_emits[0].entry, &layout_twin.desk_ask_emits[1].entry,
                                            &layout_twin.desk_added_emits[0].entry};
    check_rows_refused(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_changed_layout_in_a_fold_is_refused(ctest_t *test) {
    static const ev_entry **const rows[] = {&layout_twin.desk_folds[0].entry, &layout_twin.desk_folds[1].entry,
                                            &layout_twin.desk_folds[2].entry, &layout_twin.desk_folds[3].entry,
                                            &layout_twin.roll_folds[0].entry, &layout_twin.book_folds[0].entry};
    check_rows_refused(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_changed_layout_in_a_slot_is_refused(ctest_t *test) {
    static const ev_entry **const rows[] = {&layout_twin.desk_slots[0], &layout_twin.desk_slots[1],
                                            &layout_twin.desk_slots[2], &layout_twin.desk_slots[3],
                                            &layout_twin.desk_slots[4], &layout_twin.desk_slots[5],
                                            &layout_twin.desk_slots[6], &layout_twin.roll_slots[0]};
    check_rows_refused(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_changed_layout_in_the_second_subsystem_is_refused(ctest_t *test) {
    static const ev_entry *rows[1];
    static const ev_catalog other = {.name = "second.desk", .scope = 2, .entries = rows, .entry_count = 1};
    ev_subsystem subs[2];
    evgraft_twin_copy(&layout_twin);
    rows[0] = change_entry(&layout_twin.ask_entry);
    subs[0] = layout_twin.kiosk_subs[0];
    subs[1] = (ev_subsystem){.name = "other", .catalog = &other};
    layout_twin.kiosk.subsystems = subs;
    layout_twin.kiosk.subsystem_count = 2;
    check_twin_refused(test);
}

static void check_refused_by(ctest_t *test, const ev_system *app, const ev_entry *entry) {
    static const ev_system empty = {.name = "empty"};
    const ev_system *apps[2] = {&empty, app};
    const ev_kind_ref input = {.kind = GRAFT_DESK_ASK, .entry = change_entry(entry)};
    const ev_system foreign = {.name = "alone", .inputs = &input, .input_count = 1};
    evgraft_args args = {.foreign = &foreign, .apps = apps, .app_count = 2,
                         .table_mem = layout_buf.table, .table_bytes = sizeof layout_buf.table,
                         .state_mem = layout_buf.state, .state_bytes = sizeof layout_buf.state};
    evgraft_report report;
    evgraft_kit_fill(&layout_buf);
    CHECK_EQ_I64(test, evgraft_graft(&layout_buf.system, &args, &report), EVGRAFT_ENTRY_CHANGED);
    CHECK_EQ_STR(test, report.name, entry->name);
    CHECK(test, evgraft_kit_untouched(&layout_buf));
}

static void t_the_layout_of_the_app_is_found_in_each_kind_of_catalog(ctest_t *test) {
    static const ev_entry *const asks[] = {&evgraft_app_ask_entry};
    static const ev_entry *const rolls[] = {&evgraft_app_roll_entry};
    static const ev_catalog roll_lib = {.name = "roll", .scope = EV_SCOPE_LIBRARY, .entries = rolls, .entry_count = 1};
    static const ev_catalog *const libs[] = {&roll_lib};
    static const ev_catalog own = {.name = "main.own", .scope = 1, .entries = asks, .entry_count = 1,
                                   .libraries = libs, .library_count = 1};
    static const ev_subsystem subs[] = {{.name = "own", .catalog = &own}};
    static const ev_system app = {.name = "main", .subsystems = subs, .subsystem_count = 1,
                                  .foreign = &evgraft_app_foreign_catalog};
    check_refused_by(test, &app, &evgraft_app_ask_entry);
    check_refused_by(test, &app, &evgraft_app_roll_entry);
    check_refused_by(test, &app, &evgraft_app_refused_entry);
    check_refused_by(test, &app, &ev_rt_started_entry);
}

CTEST_SUITE("evgraft_layout",
            {"a_changed_layout_in_a_catalog_is_refused", t_a_changed_layout_in_a_catalog_is_refused},
            {"a_changed_layout_in_a_library_is_refused", t_a_changed_layout_in_a_library_is_refused},
            {"a_changed_layout_in_the_foreign_catalog_is_refused",
             t_a_changed_layout_in_the_foreign_catalog_is_refused},
            {"a_changed_layout_in_an_input_is_refused", t_a_changed_layout_in_an_input_is_refused},
            {"a_changed_layout_in_an_outlet_is_refused", t_a_changed_layout_in_an_outlet_is_refused},
            {"a_changed_layout_in_a_handler_is_refused", t_a_changed_layout_in_a_handler_is_refused},
            {"a_changed_layout_in_an_emit_is_refused", t_a_changed_layout_in_an_emit_is_refused},
            {"a_changed_layout_in_a_fold_is_refused", t_a_changed_layout_in_a_fold_is_refused},
            {"a_changed_layout_in_a_slot_is_refused", t_a_changed_layout_in_a_slot_is_refused},
            {"a_changed_layout_in_the_second_subsystem_is_refused",
             t_a_changed_layout_in_the_second_subsystem_is_refused},
            {"the_layout_of_the_app_is_found_in_each_kind_of_catalog",
             t_the_layout_of_the_app_is_found_in_each_kind_of_catalog})
