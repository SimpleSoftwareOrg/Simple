#include "lib/rt/evgraft/tests/evgraft_formkit.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evgraft/evgraft.h"

static const char forms_same[] = "same";

static bool same_bytes(const void *left, const void *right, size_t bytes) {
    if (bytes == 0) return true;
    return left != NULL && right != NULL && memcmp(left, right, bytes) == 0;
}

static const char *start_differs(const ev_instance *linked, const ev_instance *filed) {
    if ((linked->initial != NULL) != (filed->initial != NULL)) return "initial";
    if (linked->initial != NULL && !same_bytes(linked->initial, filed->initial, linked->state_bytes)) return "initial bytes";
    return forms_same;
}

static const char *state_differs(const ev_instance *linked, const ev_instance *filed) {
    if ((linked->state != NULL) != (linked->state_bytes > 0)) return "linked state";
    if (filed->state != NULL) return "filed state";
    if (linked->state_bytes != filed->state_bytes || linked->state_bytes != linked->module->state_bytes) return "state bytes";
    return start_differs(linked, filed);
}

static const char *instance_differs(const ev_instance *linked, const ev_instance *filed) {
    if (linked->module != filed->module) return "module";
    if (linked->bind_count != filed->bind_count) return "bind count";
    if (!same_bytes(linked->binds, filed->binds, linked->bind_count * sizeof(ev_bind))) return "binds";
    return state_differs(linked, filed);
}

static const char *instances_differ(const ev_instance *linked, const ev_instance *filed, uint16_t count) {
    const char *found = forms_same;
    for (uint16_t index = 0; index < count && found == forms_same; index++) found = instance_differs(&linked[index], &filed[index]);
    return found;
}

static const char *subsystem_differs(const ev_subsystem *linked, const ev_subsystem *filed) {
    if (strcmp(linked->name, filed->name) != 0) return "subsystem name";
    if (linked->catalog != filed->catalog) return "catalog";
    if (linked->instance_count != filed->instance_count) return "instance count";
    return instances_differ(linked->instances, filed->instances, linked->instance_count);
}

static bool same_kinds(const ev_kind_ref *linked, uint16_t linked_count, const ev_kind_ref *filed, uint16_t filed_count) {
    if (linked_count != filed_count) return false;
    for (uint16_t index = 0; index < linked_count; index++) {
        if (linked[index].kind != filed[index].kind || linked[index].entry != filed[index].entry) return false;
    }
    return true;
}

static const char *rows_differ(const ev_system *linked, const ev_system *filed) {
    if (linked->subsystem_count != filed->subsystem_count) return "subsystem count";
    if (linked->shared_count != filed->shared_count) return "shared count";
    if (!same_kinds(linked->inputs, linked->input_count, filed->inputs, filed->input_count)) return "inputs";
    if (!same_kinds(linked->outlets, linked->outlet_count, filed->outlets, filed->outlet_count)) return "outlets";
    return forms_same;
}

static const char *system_differs(const ev_system *linked, const ev_system *filed) {
    if (strcmp(linked->name, filed->name) != 0) return "name";
    if (linked->foreign != filed->foreign) return "foreign";
    if (linked->step_bytes != filed->step_bytes) return "step bytes";
    if (linked->inbox_bytes != filed->inbox_bytes || linked->inbox_inputs != filed->inbox_inputs) return "inbox";
    return rows_differ(linked, filed);
}

const char *evgraft_formkit_tables(const evgraft_forms *forms) {
    const char *found = system_differs(forms->linked, forms->filed);
    if (found != forms_same) return found;
    for (uint16_t index = 0; index < forms->linked->subsystem_count && found == forms_same; index++) {
        found = subsystem_differs(&forms->linked->subsystems[index], &forms->filed->subsystems[index]);
    }
    if (found != forms_same) return found;
    return instances_differ(forms->linked->shared, forms->filed->shared, forms->linked->shared_count);
}

static bool state_starts(const ev_instance *instance) {
    const unsigned char *state = instance->state;
    const unsigned char *initial = instance->initial;
    for (uint32_t index = 0; index < instance->state_bytes; index++) {
        if (state[index] != (initial == NULL ? 0u : initial[index])) return false;
    }
    return true;
}

static const char *instances_start(const ev_instance *linked, const ev_instance *grafted, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        if ((grafted[index].state != NULL) != (grafted[index].state_bytes > 0)) return "state not given";
        if (grafted[index].state != NULL && grafted[index].state == linked[index].state) return "state of the linked form";
        if (!state_starts(&grafted[index])) return "state does not start as told";
    }
    return forms_same;
}

const char *evgraft_formkit_start(const evgraft_forms *forms) {
    const ev_system *const apps[] = {forms->linked};
    const evgraft_args args = {.foreign = forms->filed, .apps = apps, .app_count = 1, .table_mem = forms->table_mem,
                               .table_bytes = forms->table_bytes, .state_mem = forms->state_mem, .state_bytes = forms->state_bytes};
    static evgraft_report report;
    ev_system grafted;
    const char *found = evgraft_formkit_tables(forms);
    if (found != forms_same) return found;
    const evgraft_rc result = evgraft_graft(&grafted, &args, &report);
    if (result != EVGRAFT_OK) return evgraft_result_name(result);
    found = instances_start(forms->linked->shared, grafted.shared, grafted.shared_count);
    for (uint16_t index = 0; index < grafted.subsystem_count && found == forms_same; index++) {
        const ev_subsystem *linked = &forms->linked->subsystems[index];
        found = instances_start(linked->instances, grafted.subsystems[index].instances, grafted.subsystems[index].instance_count);
    }
    return found;
}
