#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/root/src/root_internal.h"

static const root_driver_spec *driver_by_id(const root_memory *memory, uint8_t driver_id) {
    uint8_t count = 0;
    const root_driver_spec *drivers = root_active_drivers(memory, &count);
    for (uint8_t index = 0; index < count; index++) {
        if (drivers[index].driver_id == driver_id) return &drivers[index];
    }
    return NULL;
}

static bool wire_one(const root_memory *memory, root_wiring *wiring, const ev_application *application,
                     const root_binding *binding) {
    const root_driver_spec *spec = binding->driver == 0 ? NULL : driver_by_id(memory, binding->driver);
    root_wish wish = {.system = binding->system, .kind = binding->kind, .reply = binding->reply,
                      .slot = spec == NULL ? 0 : spec->slot, .settle = binding->settle};
    if (binding->system >= application->system_count || binding->system >= EV_MAX_SYSTEMS) return false;
    if (application->systems[binding->system] == NULL || spec == NULL || spec->wire == NULL) return false;
    if (binding->settle != NULL && !spec->takes_settle) return false;
    return spec->wire(wiring, application->systems[binding->system], &wish);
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
    crew->world->say(crew->world->context, &said);
    return ROOT_EXIT_FAILED;
}

int32_t root_wire(root_job *job) {
    const ev_application *application = job->config->host->application;
    const ev_system *front = application->systems[job->config->front];
    root_crew crew = root_crew_of(job);
    uint16_t system = 0;
    uint16_t kind = 0;
    if (!root_drivers_sound(job->config->drivers, job->config->driver_count)) return config_invalid(&crew);
    job->memory->drivers = job->config->drivers;
    job->memory->driver_count = job->config->driver_count;
    if (!root_wire_front(&job->memory->wiring, front, job->config->front)) {
        return root_fail_on(&crew, "the front system lacks an http input: ", core_str_from_cstr(front->name));
    }
    for (uint16_t index = 0; index < job->config->binding_count; index++) {
        const root_binding *binding = &job->config->bindings[index];
        if (!wire_one(job->memory, &job->memory->wiring, application, binding))
            return binding_misfit(&crew, binding->system, binding->kind);
    }
    if (root_clock_misfit(&job->memory->wiring, &system, &kind)) return binding_misfit(&crew, system, kind);
    return ROOT_GOING;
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

static void keep_front(root_job *job) {
    root_access *access = &job->memory->access;
    access->front = job->config->front;
    access->keys_selector = job->config->keys_selector;
    access->endpoints_selector = job->config->endpoints_selector;
    access->pace_selector = job->config->pace_selector;
    access->kept = job->config->kept;
    job->memory->media.page = job->config->media_page;
    job->memory->media.script = job->config->media_script;
    job->memory->media.fate = job->config->media_fate;
    job->memory->media.source = job->config->exports;
}

static int32_t start_drivers(root_job *job) {
    root_crew crew = root_crew_of(job);
    int32_t code;
    root_hosting_prepare(&crew, job->config->host);
    keep_front(job);
    code = root_drivers_init(&crew);
    if (code == ROOT_GOING) code = root_events_open(&crew);
    if (code == ROOT_GOING) root_kept_mend(&crew);
    if (code == ROOT_GOING) code = root_outlets_bound(job);
    if (code == ROOT_GOING) code = root_settle(&crew, job->config->issuer_kind);
    return code;
}

int32_t root_start(root_job *job) {
    root_crew crew = root_crew_of(job);
    int code = root_wire(job);
    if (code == ROOT_GOING) code = root_places_open(&crew);
    if (code != ROOT_GOING) return code;
    return start_drivers(job);
}
