#include "tools/measure/apart/measure_apart.h"

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/measure/catalog/measure_catalog.h"

static void look(const ev_entry **found, const ev_entry *entry) {
    for (uint16_t index = 0; *found == NULL && index < measure_library.entry_count; index++) {
        if (measure_library.entries[index] == entry) *found = entry;
    }
}

static void look_in_catalog(const ev_entry **found, const ev_catalog *catalog) {
    if (catalog == NULL) return;
    for (uint16_t index = 0; index < catalog->entry_count; index++) {
        look(found, catalog->entries[index]);
    }
}

static void look_in_handler(const ev_entry **found, const ev_handler *handler) {
    look(found, handler->entry);
    for (uint16_t index = 0; index < handler->emit_count; index++) {
        look(found, handler->emits[index].entry);
    }
}

static void look_in_selector(const ev_entry **found, const ev_selector *selector) {
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        look(found, selector->folds[index].entry);
    }
}

static void look_in_module(const ev_entry **found, const ev_module *module) {
    for (uint16_t index = 0; index < module->handler_count; index++) {
        look_in_handler(found, &module->handlers[index]);
    }
    for (uint16_t index = 0; index < module->selector_count; index++) {
        look_in_selector(found, &module->selectors[index]);
    }
    for (uint16_t index = 0; index < module->slot_count; index++) {
        look(found, module->slots[index]);
    }
}

static void look_in_subsystem(const ev_entry **found, const ev_subsystem *subsystem) {
    look_in_catalog(found, subsystem->catalog);
    for (uint16_t index = 0; index < subsystem->instance_count; index++) {
        look_in_module(found, subsystem->instances[index].module);
    }
}

static void look_in_system(const ev_entry **found, const ev_system *system) {
    look_in_catalog(found, system->foreign);
    for (uint16_t index = 0; index < system->subsystem_count; index++) {
        look_in_subsystem(found, &system->subsystems[index]);
    }
    for (uint16_t index = 0; index < system->shared_count; index++) {
        look_in_module(found, system->shared[index].module);
    }
    for (uint16_t index = 0; index < system->input_count; index++) {
        look(found, system->inputs[index].entry);
    }
    for (uint16_t index = 0; index < system->outlet_count; index++) {
        look(found, system->outlets[index].entry);
    }
}

static void look_in_routes(const ev_entry **found, const ev_route *routes, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        look(found, routes[index].entry);
    }
}

const ev_entry *measure_apart_bound(const ev_application *application) {
    const ev_entry *found = NULL;
    for (uint16_t index = 0; index < application->system_count; index++) {
        look_in_system(&found, application->systems[index]);
    }
    look_in_routes(&found, application->routes, application->route_count);
    look_in_routes(&found, application->retired, application->retired_count);
    return found;
}
