#include <stddef.h>
#include <string.h>

#include "lib/mod/acts/catalog/acts_rules.h"

static bool only_the_module_writes(const ev_entry *entry) {
    return entry == &acts_accepted_entry || entry == &acts_not_counted_entry;
}

static const ev_catalog *catalog_of(const ev_system *system, uint16_t scope) {
    if (scope == EV_SCOPE_FOREIGN) return system->foreign;
    for (uint32_t index = 0; index < system->subsystem_count; index++) {
        const ev_catalog *catalog = system->subsystems[index].catalog;
        if (catalog != NULL && catalog->scope == scope) return catalog;
    }
    return NULL;
}

static const ev_entry *entry_of(const ev_system *system, uint16_t kind) {
    const ev_catalog *catalog = catalog_of(system, kind / EV_SCOPE_KINDS);
    uint16_t place = kind % EV_SCOPE_KINDS;
    return catalog != NULL && place < catalog->entry_count ? catalog->entries[place] : NULL;
}

static bool is_the_module(const ev_module *module) {
    return strcmp(module->name, "acts.book") == 0;
}

static bool binds_ours_to_an_open_slot(const ev_system *system, const ev_instance *instance) {
    const ev_module *module = instance->module;
    for (uint32_t index = 0; index < instance->bind_count; index++) {
        const ev_bind *bind = &instance->binds[index];
        const ev_entry *entry = entry_of(system, bind->kind);
        if (bind->slot < module->slot_count && module->slots[bind->slot] != NULL) continue;
        if (entry == &acts_agreed_entry || only_the_module_writes(entry)) return true;
    }
    return false;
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
    for (uint32_t index = 0; index < module->handler_count; index++) {
        if (module->handlers[index].entry == &acts_agreed_entry || emits_of_ours(&module->handlers[index])) return false;
    }
    for (uint32_t index = 0; index < module->selector_count; index++) {
        if (folds_the_touch(&module->selectors[index])) return false;
    }
    return true;
}

static bool instances_good(const ev_system *system, const ev_instance *instances, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (is_the_module(instances[index].module)) continue;
        if (!module_good(instances[index].module) || binds_ours_to_an_open_slot(system, &instances[index])) return false;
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
    if (!borders_good(system) || !instances_good(system, system->shared, system->shared_count)) return false;
    for (uint32_t index = 0; index < system->subsystem_count; index++) {
        const ev_subsystem *subsystem = &system->subsystems[index];
        if (!instances_good(system, subsystem->instances, subsystem->instance_count)) return false;
    }
    return true;
}

static bool one_is_the_module(const ev_instance *instances, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (is_the_module(instances[index].module)) return true;
    }
    return false;
}

static bool has_the_module(const ev_system *system) {
    if (one_is_the_module(system->shared, system->shared_count)) return true;
    for (uint32_t index = 0; index < system->subsystem_count; index++) {
        const ev_subsystem *subsystem = &system->subsystems[index];
        if (one_is_the_module(subsystem->instances, subsystem->instance_count)) return true;
    }
    return false;
}

static bool route_good(const ev_application *application, const ev_route *route) {
    if (route->entry == &acts_agreed_entry) return false;
    if (!only_the_module_writes(route->entry)) return true;
    return route->into < application->system_count && !has_the_module(application->systems[route->into]);
}

bool acts_wiring_good(const ev_application *application) {
    for (uint32_t index = 0; index < application->route_count; index++) {
        if (!route_good(application, &application->routes[index])) return false;
    }
    for (uint32_t index = 0; index < application->system_count; index++) {
        if (!system_good(application->systems[index])) return false;
    }
    return true;
}
