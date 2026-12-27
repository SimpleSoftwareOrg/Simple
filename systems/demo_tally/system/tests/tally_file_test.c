#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"
#include "systems/demo_tally/system/tally_export.h"
#include "systems/demo_tally/system/tally_file.h"
#include "systems/demo_tally/system/tally_system.h"

enum { FILE_TABLE_BYTES = 16384, FILE_STATE_BYTES = 1024, FILE_KINDS = 18, FILE_REFS = 32, FILE_INSTANCES = 4,
       FILE_AREA_BYTES = 4096 };

typedef struct file_plan {
    evplan plan;
    _Alignas(8) evplan_kind kinds[FILE_KINDS];
    _Alignas(8) evplan_ref refs[FILE_REFS];
    _Alignas(8) evplan_instance instances[FILE_INSTANCES];
} file_plan;

static _Alignas(8) unsigned char table_memory[FILE_TABLE_BYTES];
static _Alignas(8) unsigned char state_memory[FILE_STATE_BYTES];
static file_plan linked_plan;
static file_plan grafted_plan;

static void check_instance(ctest_t *test, const ev_instance *linked, const ev_instance *filed) {
    CHECK(test, linked->state != NULL);
    CHECK(test, filed->state == NULL);
    CHECK(test, linked->module == filed->module);
    CHECK_EQ_U64(test, linked->state_bytes, filed->state_bytes);
    CHECK_EQ_U64(test, linked->bind_count, filed->bind_count);
    CHECK(test, linked->binds == filed->binds);
    CHECK_EQ_U64(test, linked->initial != NULL, filed->initial != NULL);
    if (linked->initial == NULL || filed->initial == NULL) return;
    CHECK_EQ_MEM(test, linked->initial, linked->state_bytes, filed->initial, filed->state_bytes);
}

static void check_subsystem(ctest_t *test, const ev_subsystem *linked, const ev_subsystem *filed) {
    CHECK_EQ_STR(test, linked->name, filed->name);
    CHECK(test, linked->catalog == filed->catalog);
    CHECK_EQ_U64(test, linked->instance_count, filed->instance_count);
    for (uint16_t index = 0; index < linked->instance_count && index < filed->instance_count; index++) {
        check_instance(test, &linked->instances[index], &filed->instances[index]);
    }
}

static void t_both_tables_are_equal_but_for_the_states(ctest_t *test) {
    ev_system linked = tally_system;
    CHECK_EQ_STR(test, linked.name, tally_file_system.name);
    CHECK_EQ_U64(test, linked.subsystem_count, tally_file_system.subsystem_count);
    for (uint16_t index = 0; index < linked.subsystem_count; index++) {
        check_subsystem(test, &linked.subsystems[index], &tally_file_system.subsystems[index]);
    }
    linked.name = tally_file_system.name;
    linked.subsystems = tally_file_system.subsystems;
    CHECK_EQ_MEM(test, &linked, sizeof linked, &tally_file_system, sizeof tally_file_system);
}

static void t_the_export_names_the_system_and_its_sizes(ctest_t *test) {
    evgraft_report report;
    CHECK_EQ_U64(test, evgraft_check_export(&simple_system, &report), EVGRAFT_OK);
    CHECK(test, simple_system.system == &tally_file_system);
}

static bool plan_of(file_plan *box, const ev_system *system) {
    const ev_system *systems[] = {system};
    ev_application application = {.name = "bench", .systems = systems, .system_count = 1};
    evplan_args args = {.application = &application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = box->kinds, .kind_cap = FILE_KINDS, .refs = box->refs, .ref_cap = FILE_REFS,
                                   .instances = box->instances, .instance_cap = FILE_INSTANCES}};
    evwire_report report;
    return evplan_build(&box->plan, &args, &report) == EVPLAN_OK;
}

static void check_same_plan(ctest_t *test, const evplan *linked, const evplan *filed) {
    CHECK_EQ_U64(test, evplan_step_bytes(linked, 0), evplan_step_bytes(filed, 0));
    CHECK_EQ_U64(test, evplan_instance_count(linked, 0), evplan_instance_count(filed, 0));
    for (uint16_t index = 0; index < counts_catalog.entry_count; index++) {
        const evplan_kind *left = evplan_kind_of(linked, 0, (uint16_t)(COUNTS_ADD + index));
        const evplan_kind *right = evplan_kind_of(filed, 0, (uint16_t)(COUNTS_ADD + index));
        CHECK(test, left != NULL && right != NULL);
        if (left == NULL || right == NULL) continue;
        CHECK_EQ_STR(test, left->entry->name, right->entry->name);
        CHECK_EQ_U64(test, left->handler_count, right->handler_count);
        CHECK_EQ_U64(test, left->fold_count, right->fold_count);
        CHECK_EQ_U64(test, left->flags, right->flags);
        CHECK_EQ_U64(test, left->bound, right->bound);
    }
}

static uint32_t add_five(ctest_t *test, const evplan *plan, unsigned char *bytes) {
    evstep_engine engine = {.plan = plan, .check_states = true};
    evstep_area area = {.bytes = bytes, .used = 0, .cap = FILE_AREA_BYTES};
    counts_add add = {.ticket = 1, .counter = 3, .amount = 5};
    counts_added added = {.ticket = 1, .counter = 3, .total = 5};
    evstep_call_args call = {.system = 0, .instance = 0, .payload = (const unsigned char *)&add,
                             .head = {.len = sizeof add, .kind = COUNTS_ADD, .seq = 1, .time_us = 100}};
    ev_head head = {.len = sizeof added, .kind = COUNTS_ADDED, .seq = 2, .time_us = 100};
    evstep_result result;
    CHECK_EQ_U64(test, evstep_call(&engine, &call, &area, &result), EVSTEP_DONE);
    CHECK_EQ_U64(test, result.records, 1);
    evstep_fold(plan, 0, &head, (const unsigned char *)&added);
    return area.used;
}

static void check_same_states(ctest_t *test, const ev_instance *linked, const ev_instance *filed) {
    const counter_state *counted = filed[0].state;
    CHECK_EQ_I64(test, counted->totals.total[2], 5);
    for (uint16_t index = 0; index < tally_system.subsystems[0].instance_count; index++) {
        CHECK(test, linked[index].state != filed[index].state);
        CHECK_EQ_MEM(test, linked[index].state, linked[index].state_bytes, filed[index].state, filed[index].state_bytes);
    }
}

static void t_a_graft_of_the_file_form_plans_and_handles_like_the_linked_one(ctest_t *test) {
    static const ev_system *const apps[] = {&tally_system};
    static _Alignas(8) unsigned char linked_bytes[FILE_AREA_BYTES];
    static _Alignas(8) unsigned char grafted_bytes[FILE_AREA_BYTES];
    evgraft_args args = {.foreign = simple_system.system, .apps = apps, .app_count = 1, .table_mem = table_memory,
                         .table_bytes = sizeof table_memory, .state_mem = state_memory,
                         .state_bytes = sizeof state_memory};
    static evgraft_report report;
    static ev_system grafted;
    CHECK_EQ_U64(test, evgraft_graft(&grafted, &args, &report), EVGRAFT_OK);
    CHECK(test, plan_of(&linked_plan, &tally_system) && plan_of(&grafted_plan, &grafted));
    check_same_plan(test, &linked_plan.plan, &grafted_plan.plan);
    uint32_t used = add_five(test, &linked_plan.plan, linked_bytes);
    CHECK(test, used > 0);
    CHECK_EQ_U64(test, add_five(test, &grafted_plan.plan, grafted_bytes), used);
    CHECK_EQ_MEM(test, linked_bytes, sizeof linked_bytes, grafted_bytes, sizeof grafted_bytes);
    check_same_states(test, tally_system.subsystems[0].instances, grafted.subsystems[0].instances);
}

CTEST_SUITE("tally_file",
            {"both_tables_are_equal_but_for_the_states", t_both_tables_are_equal_but_for_the_states},
            {"the_export_names_the_system_and_its_sizes", t_the_export_names_the_system_and_its_sizes},
            {"a_graft_of_the_file_form_plans_and_handles_like_the_linked_one",
             t_a_graft_of_the_file_form_plans_and_handles_like_the_linked_one})
