#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/root/src/root_internal.h"
#include "lib/drv/rootkeys/rootkeys.h"
#include "lib/drv/rootpages/rootpages.h"
#include "lib/drv/rootstore/rootstore.h"
#include "lib/drv/roottimes/roottimes.h"
#include "lib/drv/rootwatch/rootwatch.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"

static const root_driver_spec *driver_by_id(const root_memory *memory, uint8_t driver_id) {
    uint8_t count = 0;
    const root_driver_spec *drivers = root_active_drivers(memory, &count);
    for (uint8_t index = 0; index < count; index++) {
        if (drivers[index].driver_id == driver_id) return &drivers[index];
    }
    return NULL;
}

static uint16_t hook_input_kind(const ev_system *system, const ev_entry *entry) {
    for (uint16_t index = 0; index < system->input_count; index++) {
        if (system->inputs[index].entry == entry) return system->inputs[index].kind;
    }
    return EVHOST_NONE;
}

static bool hook_store_keep(root_wiring *wiring, uint16_t system, uint16_t stored_kind) {
    for (uint16_t index = 0; index < wiring->store_count; index++) {
        const blobs_kinds *row = &wiring->stores[index];
        if (row->system == system && row->stored_kind == stored_kind) return true;
    }
    if (wiring->store_count >= BLOBS_KINDS) return false;
    wiring->stores[wiring->store_count] =
        (blobs_kinds){.system = system, .stored_kind = stored_kind, .stored_only = true};
    wiring->store_count++;
    return true;
}

static bool hook_bind_meta(root_memory *memory, root_wiring *wiring, const ev_system *system,
                           const root_binding *binding) {
    uint16_t stored;
    if (system == NULL || memory->hooks.bound) return false;
    if (root_entry_of(system, binding->kind) != &hooks_received_entry) return false;
    stored = hook_input_kind(system, &io_blob_stored_entry);
    if (stored == EVHOST_NONE || !hook_store_keep(wiring, binding->system, stored)) return false;
    memory->hooks.system = binding->system;
    memory->hooks.received_kind = binding->kind;
    memory->hooks.blob_kind = stored;
    memory->hooks.bound = true;
    return true;
}

static bool hooks_requested(const root_config *config) {
    if (config->bindings == NULL) return false;
    for (uint16_t index = 0; index < config->binding_count; index++) {
        if (config->bindings[index].driver == ROOT_DRIVER_HOOKS) return true;
    }
    return false;
}

static bool hook_binding_ok(root_memory *memory, const ev_system *system, const root_binding *binding,
                            const root_driver_spec *spec) {
    if (binding->driver != ROOT_DRIVER_HOOKS || spec->wire != root_wire_hooks) return true;
    return hook_bind_meta(memory, &memory->wiring, system, binding);
}

static bool wire_one(root_memory *memory, root_wiring *wiring, const ev_application *application,
                     const root_binding *binding) {
    const root_driver_spec *spec;
    const ev_system *system;
    root_wish wish;
    if (binding->system >= application->system_count || binding->system >= EV_MAX_SYSTEMS) return false;
    system = application->systems[binding->system];
    if (system == NULL) return false;
    spec = driver_by_id(memory, binding->driver);
    if (spec == NULL || spec->wire == NULL) return false;
    if (binding->settle != NULL && !spec->takes_settle) return false;
    if (!hook_binding_ok(memory, system, binding, spec)) return false;
    wish = (root_wish){.system = binding->system, .kind = binding->kind, .reply = binding->reply,
                       .slot = spec->slot, .settle = binding->settle};
    return spec->wire(wiring, system, &wish);
}

static int32_t binding_misfit(const root_crew *crew, uint16_t system, uint16_t kind) {
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, "the binding ");
    core_buf_put_u64(&line, system);
    root_line_put(&line, " ");
    core_buf_put_u64(&line, kind);
    root_line_put(&line, " does not fit the application");
    root_line_say(crew, &line, true);
    return ROOT_EXIT_FAILED;
}

static int32_t config_invalid(const root_crew *crew) {
    root_said said = {.line = core_str_from_cstr("root: the root configuration is invalid"), .error = true};
    root_say(crew->world, &said);
    return ROOT_EXIT_FAILED;
}

static int32_t wire_bindings(root_job *job, const ev_application *application) {
    root_crew crew = root_crew_of(job);
    for (uint16_t index = 0; index < job->config->binding_count; index++) {
        const root_binding *binding = &job->config->bindings[index];
        if (!wire_one(job->memory, &job->memory->wiring, application, binding)) {
            return binding_misfit(&crew, binding->system, binding->kind);
        }
    }
    return ROOT_GOING;
}

static int32_t take_drivers(root_job *job) {
    root_crew crew = root_crew_of(job);
    uint8_t count = 0;
    const root_driver_spec *drivers;
    int32_t code;
    job->memory->drivers = job->config->drivers;
    job->memory->driver_count = job->config->driver_count;
    job->memory->hooks.planned = hooks_requested(job->config);
    drivers = root_active_drivers(job->memory, &count);
    root_keys_seat(&crew, drivers, count);
    drivers = root_active_drivers(job->memory, &count);
    code = root_store_seat(&crew, drivers, count);
    drivers = root_active_drivers(job->memory, &count);
    root_pages_seat(&crew, drivers, count);
    drivers = root_active_drivers(job->memory, &count);
    if (code == ROOT_GOING) code = root_line_seat(&crew, drivers, count);
    return code;
}

static void keep_front(root_job *job) {
    root_access *access = &job->memory->access;
    access->front = job->config->front;
    access->keys_selector = job->config->keys_selector;
    access->endpoints_selector = job->config->endpoints_selector;
    access->pace_selector = job->config->pace_selector;
    access->kept = job->config->kept;
    job->memory->identifiers = job->config->identifiers;
    job->memory->identifier_count = job->config->identifier_count;
    job->memory->media.page = job->config->media_page;
    job->memory->media.script = job->config->media_script;
    job->memory->media.fate = job->config->media_fate;
    job->memory->media.source = job->config->exports;
}

static int32_t clock_fits(root_job *job) {
    const root_crew crew = root_crew_of(job);
    uint16_t system = 0;
    uint16_t kind = 0;
    return root_clock_misfit(&job->memory->wiring, &system, &kind) ? binding_misfit(&crew, system, kind) : ROOT_GOING;
}

int32_t root_wire(root_job *job) {
    const ev_application *application = job->config->host->application;
    const ev_system *front = application->systems[job->config->front];
    root_crew crew = root_crew_of(job);
    int32_t code;
    if (!root_drivers_sound(job->config->drivers, job->config->driver_count)) return config_invalid(&crew);
    code = root_watch_fits(&crew, job->config->watch);
    if (code == ROOT_GOING) code = take_drivers(job);
    if (code != ROOT_GOING) return code;
    if (!root_wire_front(&job->memory->wiring, front, job->config->front)) {
        return root_fail_on(&crew, "the front system lacks an http input: ", core_str_from_cstr(front->name));
    }
    code = wire_bindings(job, application);
    keep_front(job);
    return code == ROOT_GOING ? clock_fits(job) : code;
}

int32_t root_outlets_bound(root_job *job) {
    const ev_application *application = job->config->host->application;
    root_crew crew = root_crew_of(job);
    uint16_t system = 0;
    uint16_t kind = 0;
    core_buf_t line;
    if (!root_unbound_outlet(&job->memory->wiring, application, &system, &kind)) return ROOT_GOING;
    root_line_open(&crew, &line);
    root_line_put(&line, "the outlet ");
    root_line_put(&line, application->systems[system]->name);
    root_line_put(&line, " ");
    core_buf_put_u64(&line, kind);
    root_line_put(&line, " has no driver");
    root_line_say(&crew, &line, true);
    return ROOT_EXIT_FAILED;
}

static int32_t wired_to_the_end(root_job *job) {
    root_crew crew = root_crew_of(job);
    const int32_t code = root_outlets_bound(job);
    return code == ROOT_GOING ? root_watch_stands(&crew) : code;
}

static void prepare(root_job *job) {
    const root_crew crew = root_crew_of(job);
    root_times_start(&crew, job->config->request_times);
    root_watch_begin(&crew, job->config->watch);
    root_hosting_prepare(&crew, job->config->host);
}

int32_t root_start_drivers(root_job *job) {
    root_crew crew = root_crew_of(job);
    int32_t code;
    prepare(job);
    root_keys_start(&crew, root_keys_of);
    root_pages_start(&crew, root_keys_of);
    code = root_drivers_init(&crew);
    if (code == ROOT_GOING) code = root_events_open(&crew);
    if (code == ROOT_GOING) root_kept_mend(&crew);
    if (code == ROOT_GOING) code = wired_to_the_end(job);
    if (code == ROOT_GOING) code = root_settle(&crew, job->config->issuer_kind);
    if (code == ROOT_GOING) root_keys_clear(&crew);
    if (code == ROOT_GOING) root_pages_open(&crew);
    return code;
}

int32_t root_start(root_job *job) {
    root_crew crew = root_crew_of(job);
    int32_t code = root_wire(job);
    if (code == ROOT_GOING) code = root_places_open(&crew);
    if (code != ROOT_GOING) return code;
    return root_start_drivers(job);
}
