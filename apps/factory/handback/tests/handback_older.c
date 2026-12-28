#include "apps/factory/handback/tests/handback_older.h"

#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/system/factory_system.h"

enum { OLDER_SUBSYSTEMS = 8, OLDER_MODULES = 64, OLDER_PARTS = 512, OLDER_SYSTEMS = 4, OLDER_CATALOGS = 3 };

static const uint16_t older_firsts[OLDER_CATALOGS] = {RUN_PATCH_GUARDED, PROJECTS_HELD, SCREEN_UI_VIEWER};
static ev_catalog older_catalogs[OLDER_CATALOGS];
static ev_kind_ref older_inputs[OLDER_PARTS];
static ev_subsystem older_subsystems[OLDER_SUBSYSTEMS];
static ev_instance older_instances[OLDER_MODULES];
static ev_module older_modules[OLDER_MODULES];
static ev_selector older_selectors[OLDER_PARTS];
static ev_fold older_folds[OLDER_PARTS];
static ev_handler older_handlers[OLDER_PARTS];
static ev_emit older_emits[OLDER_PARTS];
static const ev_module *older_from[OLDER_MODULES];
static size_t used_modules;
static size_t used_selectors;
static size_t used_folds;
static size_t used_handlers;
static size_t used_emits;
static ev_system older_system;
static const ev_system *older_systems[OLDER_SYSTEMS];
static ev_application older_application;
static evhost_config older_host;

static bool known(uint16_t kind) {
    for (size_t index = 0; index < OLDER_CATALOGS; index++) {
        if (kind >= older_firsts[index] && kind / EV_SCOPE_KINDS == older_firsts[index] / EV_SCOPE_KINDS) return false;
    }
    return true;
}

static void keep_folds(ev_selector *selector) {
    const ev_fold *all = selector->folds;
    uint16_t count = selector->fold_count;
    selector->folds = &older_folds[used_folds];
    selector->fold_count = 0;
    for (uint16_t index = 0; index < count; index++) {
        if (!known(all[index].kind)) continue;
        older_folds[used_folds] = all[index];
        used_folds++;
        selector->fold_count++;
    }
}

static void keep_emits(ev_handler *handler) {
    const ev_emit *all = handler->emits;
    uint16_t count = handler->emit_count;
    handler->emits = &older_emits[used_emits];
    handler->emit_count = 0;
    for (uint16_t index = 0; index < count; index++) {
        if (!known(all[index].kind)) continue;
        older_emits[used_emits] = all[index];
        used_emits++;
        handler->emit_count++;
    }
}

static void keep_handlers(ev_module *module) {
    const ev_handler *all = module->handlers;
    uint16_t count = module->handler_count;
    module->handlers = &older_handlers[used_handlers];
    module->handler_count = 0;
    for (uint16_t index = 0; index < count; index++) {
        if (!known(all[index].kind)) continue;
        older_handlers[used_handlers] = all[index];
        keep_emits(&older_handlers[used_handlers]);
        used_handlers++;
        module->handler_count++;
    }
}

static void keep_module(ev_module *module) {
    const ev_selector *all = module->selectors;
    if (module->selector_count > 0u) module->selectors = &older_selectors[used_selectors];
    for (uint16_t index = 0; index < module->selector_count; index++) {
        older_selectors[used_selectors + index] = all[index];
        keep_folds(&older_selectors[used_selectors + index]);
    }
    used_selectors += module->selector_count;
    keep_handlers(module);
}

static const ev_module *older_module(const ev_module *module) {
    for (size_t index = 0; index < used_modules; index++) {
        if (older_from[index] == module) return &older_modules[index];
    }
    older_from[used_modules] = module;
    older_modules[used_modules] = *module;
    keep_module(&older_modules[used_modules]);
    used_modules++;
    return &older_modules[used_modules - 1u];
}

static const ev_instance *keep_instances(const ev_instance *all, size_t count, size_t used) {
    memcpy(&older_instances[used], all, count * sizeof older_instances[0]);
    for (size_t index = used; index < used + count; index++) older_instances[index].module = older_module(older_instances[index].module);
    return &older_instances[used];
}

static void keep_catalog(ev_subsystem *subsystem) {
    for (size_t index = 0; index < OLDER_CATALOGS; index++) {
        if (subsystem->catalog->scope != older_firsts[index] / EV_SCOPE_KINDS) continue;
        older_catalogs[index] = *subsystem->catalog;
        older_catalogs[index].entry_count = older_firsts[index] % EV_SCOPE_KINDS;
        subsystem->catalog = &older_catalogs[index];
    }
}

static void keep_inputs(void) {
    const ev_kind_ref *all = older_system.inputs;
    uint16_t count = older_system.input_count;
    older_system.inputs = older_inputs;
    older_system.input_count = 0;
    for (uint16_t index = 0; index < count; index++) {
        if (!known(all[index].kind)) continue;
        older_inputs[older_system.input_count] = all[index];
        older_system.input_count++;
    }
}

static void make_system(void) {
    size_t used = 0;
    older_system = factory_system;
    memcpy(older_subsystems, older_system.subsystems, older_system.subsystem_count * sizeof older_subsystems[0]);
    older_system.subsystems = older_subsystems;
    for (uint16_t index = 0; index < older_system.subsystem_count; index++) {
        older_subsystems[index].instances = keep_instances(older_subsystems[index].instances, older_subsystems[index].instance_count, used);
        used += older_subsystems[index].instance_count;
        keep_catalog(&older_subsystems[index]);
    }
    older_system.shared = keep_instances(older_system.shared, older_system.shared_count, used);
    keep_inputs();
}

void handback_older_make(handback_plan *plan) {
    make_system();
    older_application = factory_application;
    memcpy(older_systems, older_application.systems, older_application.system_count * sizeof older_systems[0]);
    older_systems[FACTORY_TASK] = &older_system;
    older_application.systems = older_systems;
    older_host = factory_host;
    older_host.application = &older_application;
    *plan = handback_today;
    plan->host = &older_host;
}
