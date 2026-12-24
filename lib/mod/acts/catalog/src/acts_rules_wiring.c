#include <stddef.h>
#include <string.h>

#include "lib/mod/acts/catalog/acts_rules.h"

static bool only_the_module_writes(const ev_entry *entry) {
    return entry == &acts_accepted_entry || entry == &acts_not_counted_entry;
}

static bool emits_of_ours(const ev_handler *handler) {
    for (uint32_t index = 0; index < handler->emit_count; index++) {
        const ev_entry *entry = handler->emits[index].entry;
        if (entry == &acts_agreed_entry || only_the_module_writes(entry)) return true;
    }
    return false;
}

static bool folds_the_touch(const ev_selector *selector) {
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].entry == &acts_agreed_entry) return true;
    }
    return false;
}

static bool module_good(const ev_module *module) {
    if (strcmp(module->name, "acts.book") == 0) return true;
    for (uint32_t index = 0; index < module->handler_count; index++) {
        if (module->handlers[index].entry == &acts_agreed_entry || emits_of_ours(&module->handlers[index])) return false;
    }
    for (uint32_t index = 0; index < module->selector_count; index++) {
        if (folds_the_touch(&module->selectors[index])) return false;
    }
    return true;
}

static bool instances_good(const ev_instance *instances, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (!module_good(instances[index].module)) return false;
    }
    return true;
}

static bool borders_good(const ev_system *system) {
    for (uint32_t index = 0; index < system->outlet_count; index++) {
        if (system->outlets[index].entry == &acts_agreed_entry) return false;
    }
    for (uint32_t index = 0; index < system->input_count; index++) {
        if (only_the_module_writes(system->inputs[index].entry)) return false;
    }
    return true;
}

static bool system_good(const ev_system *system) {
    if (!borders_good(system) || !instances_good(system->shared, system->shared_count)) return false;
    for (uint32_t index = 0; index < system->subsystem_count; index++) {
        const ev_subsystem *subsystem = &system->subsystems[index];
        if (!instances_good(subsystem->instances, subsystem->instance_count)) return false;
    }
    return true;
}

bool acts_wiring_good(const ev_application *application) {
    for (uint32_t index = 0; index < application->route_count; index++) {
        if (application->routes[index].entry == &acts_agreed_entry) return false;
    }
    for (uint32_t index = 0; index < application->system_count; index++) {
        if (!system_good(application->systems[index])) return false;
    }
    return true;
}
