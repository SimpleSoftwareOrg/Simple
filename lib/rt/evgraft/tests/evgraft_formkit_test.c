#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evgraft/tests/evgraft_formkit.h"

enum { FORM_STATE_BYTES = 16, FORM_KIND = 1, FORM_TABLE_BYTES = 4096 };

static const ev_module form_module = {.name = "form.part", .state_bytes = FORM_STATE_BYTES};
static const ev_module other_module = {.name = "form.other", .state_bytes = FORM_STATE_BYTES};
static const ev_catalog form_catalog = {.name = "form"};
static const ev_entry form_entry = {.name = "form.asked"};
static const ev_entry other_entry = {.name = "form.other"};
static const unsigned char form_initial[FORM_STATE_BYTES] = {1, 2, 3};
static const unsigned char other_initial[FORM_STATE_BYTES] = {1, 2, 4};
static const ev_bind form_binds[] = {{0, FORM_KIND}};
static const ev_bind other_binds[] = {{1, FORM_KIND}};
static unsigned char form_memory[FORM_STATE_BYTES];

typedef struct form_box {
    ev_instance instance;
    ev_instance shared;
    ev_subsystem subsystem;
    ev_kind_ref input;
    ev_kind_ref outlet;
    ev_system system;
} form_box;

static form_box linked;
static form_box filed;

static void fill(form_box *box, void *state) {
    box->instance = (ev_instance){.module = &form_module, .state = state, .initial = form_initial, .state_bytes = FORM_STATE_BYTES,
                                  .binds = form_binds, .bind_count = 1};
    box->shared = (ev_instance){.module = &form_module, .state = state, .state_bytes = FORM_STATE_BYTES};
    box->subsystem = (ev_subsystem){.name = "form", .catalog = &form_catalog, .instances = &box->instance, .instance_count = 1};
    box->input = (ev_kind_ref){.kind = FORM_KIND, .entry = &form_entry};
    box->outlet = (ev_kind_ref){.kind = FORM_KIND, .entry = &form_entry};
    box->system = (ev_system){.name = "form", .subsystems = &box->subsystem, .subsystem_count = 1, .shared = &box->shared,
                              .shared_count = 1, .inputs = &box->input, .input_count = 1, .outlets = &box->outlet,
                              .outlet_count = 1, .step_bytes = 1, .inbox_bytes = 1, .inbox_inputs = 1};
}

static void fresh(void) {
    fill(&linked, form_memory);
    fill(&filed, NULL);
}

static const char *judged(void) {
    const evgraft_forms forms = {.linked = &linked.system, .filed = &filed.system};
    const char *found = evgraft_formkit_tables(&forms);
    fresh();
    return found;
}

static void t_two_forms_that_differ_in_their_states_alone_are_the_same(ctest_t *test) {
    fresh();
    CHECK_EQ_STR(test, judged(), "same");
}

static void t_a_changed_row_of_an_instance_is_named(ctest_t *test) {
    fresh();
    filed.instance.module = &other_module;
    CHECK_EQ_STR(test, judged(), "module");
    linked.instance.state = NULL;
    CHECK_EQ_STR(test, judged(), "linked state");
    filed.instance.state = form_memory;
    CHECK_EQ_STR(test, judged(), "filed state");
    filed.instance.state_bytes = FORM_STATE_BYTES - 1;
    CHECK_EQ_STR(test, judged(), "state bytes");
    filed.instance.bind_count = 0;
    CHECK_EQ_STR(test, judged(), "bind count");
    filed.instance.binds = other_binds;
    CHECK_EQ_STR(test, judged(), "binds");
    filed.instance.initial = NULL;
    CHECK_EQ_STR(test, judged(), "initial");
    filed.instance.initial = other_initial;
    CHECK_EQ_STR(test, judged(), "initial bytes");
    filed.shared.state = form_memory;
    CHECK_EQ_STR(test, judged(), "filed state");
}

static void t_a_changed_row_of_the_system_is_named(ctest_t *test) {
    fresh();
    filed.system.name = "other";
    CHECK_EQ_STR(test, judged(), "name");
    filed.system.foreign = &form_catalog;
    CHECK_EQ_STR(test, judged(), "foreign");
    filed.system.step_bytes = 2;
    CHECK_EQ_STR(test, judged(), "step bytes");
    filed.system.inbox_inputs = 2;
    CHECK_EQ_STR(test, judged(), "inbox");
    filed.system.subsystem_count = 0;
    CHECK_EQ_STR(test, judged(), "subsystem count");
    filed.system.shared_count = 0;
    CHECK_EQ_STR(test, judged(), "shared count");
    filed.input.entry = &other_entry;
    CHECK_EQ_STR(test, judged(), "inputs");
    filed.system.outlet_count = 0;
    CHECK_EQ_STR(test, judged(), "outlets");
}

static void t_a_changed_subsystem_is_named(ctest_t *test) {
    fresh();
    filed.subsystem.name = "other";
    CHECK_EQ_STR(test, judged(), "subsystem name");
    filed.subsystem.catalog = NULL;
    CHECK_EQ_STR(test, judged(), "catalog");
    filed.subsystem.instance_count = 0;
    CHECK_EQ_STR(test, judged(), "instance count");
}

static void t_a_file_form_that_brings_its_states_is_not_started(ctest_t *test) {
    static _Alignas(8) unsigned char tables[FORM_TABLE_BYTES];
    static _Alignas(8) unsigned char states[FORM_TABLE_BYTES];
    const evgraft_forms forms = {.linked = &linked.system, .filed = &linked.system, .table_mem = tables,
                                 .table_bytes = sizeof tables, .state_mem = states, .state_bytes = sizeof states};
    fresh();
    CHECK_EQ_STR(test, evgraft_formkit_start(&forms), "filed state");
}

CTEST_SUITE("evgraft_formkit",
            {"two_forms_that_differ_in_their_states_alone_are_the_same", t_two_forms_that_differ_in_their_states_alone_are_the_same},
            {"a_changed_row_of_an_instance_is_named", t_a_changed_row_of_an_instance_is_named},
            {"a_changed_row_of_the_system_is_named", t_a_changed_row_of_the_system_is_named},
            {"a_changed_subsystem_is_named", t_a_changed_subsystem_is_named},
            {"a_file_form_that_brings_its_states_is_not_started", t_a_file_form_that_brings_its_states_is_not_started})
