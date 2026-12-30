#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evgraft/tests/evgraft_demo_app.h"
#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"
#include "lib/rt/evgraft/tests/evgraft_kit.h"

static evgraft_kit_buf drop_buf;
static declare_state held_declare_state;
static declare_tool fake_foreign_tools[1];

static bool in_twin(const void *ptr) {
    uintptr_t addr = (uintptr_t)ptr;
    uintptr_t start = (uintptr_t)&evgraft_twin_bundle;
    return ptr != NULL && addr >= start && (addr - start) < sizeof evgraft_twin_bundle;
}

static void check_entry_rows(ctest_t *test, const ev_entry *entry) {
    CHECK(test, entry != NULL && !in_twin(entry));
    if (entry == NULL) return;
    CHECK(test, !in_twin(entry->fields));
    CHECK(test, !in_twin(entry->tail_fields));
}

static void check_handler_rows(ctest_t *test, const ev_module *mod) {
    for (uint16_t idx = 0; idx < mod->handler_count; idx++) {
        check_entry_rows(test, mod->handlers[idx].entry);
        CHECK(test, !in_twin(mod->handlers[idx].emits));
        for (uint16_t emit = 0; emit < mod->handlers[idx].emit_count; emit++) {
            check_entry_rows(test, mod->handlers[idx].emits[emit].entry);
        }
    }
}

static void check_selector_rows(ctest_t *test, const ev_module *mod) {
    for (uint16_t idx = 0; idx < mod->selector_count; idx++) {
        CHECK(test, !in_twin(mod->selectors[idx].folds));
        for (uint16_t fold = 0; fold < mod->selectors[idx].fold_count; fold++) {
            check_entry_rows(test, mod->selectors[idx].folds[fold].entry);
        }
    }
}

static void check_module_rows(ctest_t *test, const ev_module *mod) {
    CHECK(test, !in_twin(mod));
    CHECK(test, !in_twin(mod->handlers));
    CHECK(test, !in_twin(mod->reads));
    CHECK(test, !in_twin(mod->selectors));
    CHECK(test, !in_twin(mod->slots));
    check_handler_rows(test, mod);
    check_selector_rows(test, mod);
    for (uint16_t idx = 0; idx < mod->slot_count; idx++) check_entry_rows(test, mod->slots[idx]);
}

static void check_catalog_rows(ctest_t *test, const ev_catalog *cat) {
    if (cat == NULL) return;
    CHECK(test, !in_twin(cat));
    CHECK(test, !in_twin(cat->entries));
    CHECK(test, !in_twin(cat->libraries));
    for (uint16_t idx = 0; idx < cat->entry_count; idx++) check_entry_rows(test, cat->entries[idx]);
    for (uint16_t lib = 0; lib < cat->library_count; lib++) check_catalog_rows(test, cat->libraries[lib]);
}

static void check_instance_rows(ctest_t *test, const ev_instance *instances, uint16_t count) {
    CHECK(test, instances != NULL && !in_twin(instances));
    for (uint16_t idx = 0; idx < count; idx++) {
        CHECK(test, !in_twin(instances[idx].state));
        CHECK(test, !in_twin(instances[idx].initial));
        CHECK(test, !in_twin(instances[idx].binds));
        check_module_rows(test, instances[idx].module);
    }
}

static void check_ref_rows(ctest_t *test, const ev_kind_ref *refs, uint16_t count) {
    CHECK(test, refs != NULL && !in_twin(refs));
    for (uint16_t idx = 0; idx < count; idx++) check_entry_rows(test, refs[idx].entry);
}

static void t_nothing_points_into_the_foreign_system_but_code_and_text(ctest_t *test) {
    evgraft_report greport;
    evgraft_drop_report dreport;
    evgraft_range range = {.base = &evgraft_twin_bundle, .bytes = sizeof evgraft_twin_bundle};
    const ev_system *sys = &drop_buf.system;
    CHECK_EQ_I64(test, evgraft_kit_graft_twin(&drop_buf, &greport), EVGRAFT_OK);
    CHECK_EQ_I64(test, evgraft_drop(sys, &range, &dreport), EVGRAFT_OK);
    CHECK_EQ_U64(test, dreport.table_hits, 0);
    CHECK_EQ_U64(test, dreport.state_hits, 0);
    CHECK(test, !in_twin(sys->subsystems));
    check_catalog_rows(test, sys->subsystems[0].catalog);
    check_catalog_rows(test, sys->foreign);
    check_instance_rows(test, sys->subsystems[0].instances, 2);
    check_instance_rows(test, sys->shared, 1);
    check_ref_rows(test, sys->inputs, 1);
    check_ref_rows(test, sys->outlets, 1);
    CHECK_EQ_U64(test, sys->subsystems[0].instances[1].bind_count, 1);
    CHECK_EQ_U64(test, sys->subsystems[0].instances[1].binds[0].slot, 0);
    CHECK_EQ_U64(test, sys->subsystems[0].instances[1].binds[0].kind, GRAFT_DESK_ROLL);
}

static void t_an_address_left_in_a_state_is_found(ctest_t *test) {
    static const ev_entry *const entries[] = {&declare_row_entry};
    static const ev_catalog cat = {.name = "app.declare", .scope = 1, .entries = entries, .entry_count = 1};
    ev_instance inst = {.module = &declare_module, .state = &held_declare_state, .state_bytes = sizeof(declare_state)};
    ev_subsystem sub = {.name = "declare", .catalog = &cat, .instances = &inst, .instance_count = 1};
    ev_system sys = {.name = "app", .subsystems = &sub, .subsystem_count = 1};
    evgraft_range range = {.base = fake_foreign_tools, .bytes = sizeof fake_foreign_tools};
    evgraft_drop_report report;
    memset(&held_declare_state, 0, sizeof held_declare_state);
    CHECK_EQ_I64(test, evgraft_drop(&sys, &range, &report), EVGRAFT_OK);
    held_declare_state.table.tools = fake_foreign_tools;
    CHECK_EQ_I64(test, evgraft_drop(&sys, &range, &report), EVGRAFT_IN_USE);
    CHECK_EQ_U64(test, report.table_hits, 0);
    CHECK_EQ_U64(test, report.state_hits, 1);
    CHECK_EQ_U64(test, report.first_instance, 0);
    CHECK_EQ_U64(test, report.first_offset, offsetof(declare_state, table));
}

static void check_state_word(ctest_t *test, const ev_instance *inst, uint32_t offset, uint16_t ordinal) {
    evgraft_range range = {.base = fake_foreign_tools, .bytes = sizeof fake_foreign_tools};
    evgraft_drop_report report;
    evgraft_report greport;
    const void *left = fake_foreign_tools;
    CHECK_EQ_I64(test, evgraft_kit_graft_twin(&drop_buf, &greport), EVGRAFT_OK);
    CHECK_EQ_I64(test, evgraft_drop(&drop_buf.system, &range, &report), EVGRAFT_OK);
    memcpy((unsigned char *)inst->state + offset, &left, sizeof left);
    CHECK_EQ_I64(test, evgraft_drop(&drop_buf.system, &range, &report), EVGRAFT_IN_USE);
    CHECK_EQ_U64(test, report.table_hits, 0);
    CHECK_EQ_U64(test, report.state_hits, 1);
    CHECK_EQ_U64(test, report.first_instance, ordinal);
    CHECK_EQ_U64(test, report.first_offset, offset);
}

static void t_an_address_in_every_word_of_a_state_is_found(ctest_t *test) {
    evgraft_report greport;
    CHECK_EQ_I64(test, evgraft_kit_graft_twin(&drop_buf, &greport), EVGRAFT_OK);
    check_state_word(test, &drop_buf.system.subsystems[0].instances[0], 0, 0);
    check_state_word(test, &drop_buf.system.subsystems[0].instances[0], GRAFT_DESK_STATE_BYTES - 8, 0);
    check_state_word(test, &drop_buf.system.subsystems[0].instances[1], GRAFT_ROLL_STATE_BYTES - 8, 1);
}

static void t_an_address_in_the_state_of_a_shared_instance_is_found(ctest_t *test) {
    evgraft_report greport;
    CHECK_EQ_I64(test, evgraft_kit_graft_twin(&drop_buf, &greport), EVGRAFT_OK);
    check_state_word(test, &drop_buf.system.shared[0], 0, 2);
    check_state_word(test, &drop_buf.system.shared[0], GRAFT_BOOK_STATE_BYTES - 8, 2);
}

static void t_a_table_pointer_left_in_the_foreign_system_is_found(ctest_t *test) {
    evgraft_range range = {.base = &evgraft_twin_bundle, .bytes = sizeof evgraft_twin_bundle};
    evgraft_drop_report report;
    CHECK_EQ_I64(test, evgraft_drop(&evgraft_twin_bundle.kiosk, &range, &report), EVGRAFT_IN_USE);
    CHECK(test, report.table_hits > 0);
    CHECK_EQ_U64(test, report.state_hits, 0);
}

static void t_single_module_pointer_is_counted_once(ctest_t *test) {
    static const ev_entry *const entries[] = {&declare_row_entry};
    static const ev_catalog cat = {.name = "app.declare", .scope = 1, .entries = entries, .entry_count = 1};
    ev_instance inst = {.module = &declare_module, .state = &held_declare_state, .state_bytes = sizeof(declare_state)};
    ev_subsystem sub = {.name = "declare", .catalog = &cat, .instances = &inst, .instance_count = 1};
    ev_system sys = {.name = "app", .subsystems = &sub, .subsystem_count = 1};
    evgraft_range range = {.base = &declare_module, .bytes = sizeof declare_module};
    evgraft_drop_report report;
    memset(&held_declare_state, 0, sizeof held_declare_state);
    CHECK_EQ_I64(test, evgraft_drop(&sys, &range, &report), EVGRAFT_IN_USE);
    CHECK_EQ_U64(test, report.table_hits, 1);
    CHECK_EQ_U64(test, report.state_hits, 0);
}

static void t_shared_module_pointer_is_counted_once(ctest_t *test) {
    static const ev_entry *const entries[] = {&declare_row_entry};
    static const ev_catalog cat = {.name = "app.declare", .scope = 1, .entries = entries, .entry_count = 1};
    ev_instance insts[2] = {
        {.module = &declare_module, .state = &held_declare_state, .state_bytes = sizeof(declare_state)},
        {.module = &declare_module, .state = &held_declare_state, .state_bytes = sizeof(declare_state)},
    };
    ev_subsystem sub = {.name = "declare", .catalog = &cat, .instances = insts, .instance_count = 2};
    ev_system sys = {.name = "app", .subsystems = &sub, .subsystem_count = 1};
    evgraft_range range = {.base = &declare_module, .bytes = sizeof declare_module};
    evgraft_drop_report report;
    memset(&held_declare_state, 0, sizeof held_declare_state);
    CHECK_EQ_I64(test, evgraft_drop(&sys, &range, &report), EVGRAFT_IN_USE);
    CHECK_EQ_U64(test, report.table_hits, 1);
    CHECK_EQ_U64(test, report.state_hits, 0);
}

CTEST_SUITE("evgraft_drop",
            {"nothing_points_into_the_foreign_system_but_code_and_text",
             t_nothing_points_into_the_foreign_system_but_code_and_text},
            {"an_address_left_in_a_state_is_found", t_an_address_left_in_a_state_is_found},
            {"an_address_in_every_word_of_a_state_is_found", t_an_address_in_every_word_of_a_state_is_found},
            {"an_address_in_the_state_of_a_shared_instance_is_found",
             t_an_address_in_the_state_of_a_shared_instance_is_found},
            {"a_table_pointer_left_in_the_foreign_system_is_found",
             t_a_table_pointer_left_in_the_foreign_system_is_found},
            {"single_module_pointer_is_counted_once", t_single_module_pointer_is_counted_once},
            {"shared_module_pointer_is_counted_once", t_shared_module_pointer_is_counted_once})
