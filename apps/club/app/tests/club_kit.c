#include <stddef.h>

#include "apps/club/app/tests/club_kit.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/upload/catalog/upload_catalog.h"
#include "lib/sim/testfit/testfit.h"

static const ev_catalog *catalog_of(const ev_system *system, uint16_t scope) {
    if (scope == EV_SCOPE_FOREIGN) return system->foreign;
    for (uint16_t index = 0; index < system->subsystem_count; index++) {
        if (system->subsystems[index].catalog->scope == scope) return system->subsystems[index].catalog;
    }
    return NULL;
}

const ev_entry *club_entry_of(const ev_system *system, uint16_t kind) {
    const ev_catalog *catalog;
    if (kind == EV_KIND_STEP_REFUSED) return &ev_rt_step_refused_entry;
    catalog = catalog_of(system, kind / EV_SCOPE_KINDS);
    if (catalog == NULL || kind % EV_SCOPE_KINDS >= catalog->entry_count) return NULL;
    return catalog->entries[kind % EV_SCOPE_KINDS];
}

static bool listed(const ev_kind_ref *refs, uint16_t count, uint16_t kind) {
    for (uint16_t index = 0; index < count; index++) {
        if (refs[index].kind == kind) return true;
    }
    return false;
}

bool club_outlet_of(const ev_system *system, uint16_t kind) {
    return listed(system->outlets, system->outlet_count, kind);
}

bool club_input_of(const ev_system *system, uint16_t kind) {
    return listed(system->inputs, system->input_count, kind);
}

static bool socket_entry(const ev_entry *entry) {
    return entry == &http_send_entry || entry == &http_send_blob_entry || entry == &http_received_entry ||
           entry == &http_refused_entry || entry == &ev_rt_step_refused_entry;
}

static bool in_scope(const ev_system *system, uint16_t scope, const ev_entry *entry) {
    for (uint16_t index = 0; index < catalog_of(system, scope)->entry_count; index++) {
        if (catalog_of(system, scope)->entries[index] == entry) return true;
    }
    return false;
}

static bool outcall_pair_fits(const ev_system *system, const root_binding *binding,
                             const ev_entry *request, const ev_entry *answered) {
    uint16_t scope = binding->kind / EV_SCOPE_KINDS;
    if (club_entry_of(system, binding->kind) != request) return false;
    if (binding->reply / EV_SCOPE_KINDS != scope) return false;
    if (club_entry_of(system, binding->reply) != answered) return false;
    if (!club_input_of(system, binding->reply)) return false;
    return in_scope(system, scope, &io_blob_stored_entry);
}

static bool outcall_fits(const ev_system *system, const root_binding *binding) {
    if (outcall_pair_fits(system, binding, &outcall_request_entry, &outcall_answered_entry)) return true;
    if (outcall_pair_fits(system, binding, &outcall_request_blobs_entry, &outcall_answered_blobs_entry)) return true;
    return outcall_pair_fits(system, binding, &outcall_request_headers_entry, &outcall_answered_headers_entry);
}

static bool store_fits(const ev_system *system, const root_binding *binding, const ev_entry *entry) {
    if (entry != &io_blob_part_entry && entry != &io_blob_close_entry) return false;
    if (binding->reply / EV_SCOPE_KINDS != binding->kind / EV_SCOPE_KINDS) return false;
    return club_entry_of(system, binding->reply) == &io_blob_stored_entry && club_input_of(system, binding->reply);
}

static bool clock_fits(const ev_system *system, const root_binding *binding, const ev_entry *entry) {
    if (entry == &ev_rt_step_refused_entry) return true;
    if (entry == &clock_wake_entry) return club_outlet_of(system, binding->kind);
    return entry == &clock_tick_entry && club_input_of(system, binding->kind);
}

static bool media_entry(const ev_entry *entry) {
    const ev_entry *const all[] = {&upload_asked_entry, &upload_finished_entry, &upload_sent_entry, &upload_answer_entry,
                                   &upload_serve_entry, &upload_revoked_entry,  &upload_sweep_entry};
    for (size_t index = 0; index < sizeof all / sizeof all[0]; index++) {
        if (all[index] == entry) return true;
    }
    return false;
}

static bool media_fits(const ev_system *system, const root_binding *binding, const ev_entry *entry) {
    bool told = entry == &upload_asked_entry || entry == &upload_finished_entry || entry == &upload_sent_entry;
    if (binding->reply != 0u) return false;
    if (entry == &ev_rt_step_refused_entry) return true;
    return media_entry(entry) && (!told || club_input_of(system, binding->kind));
}

static bool club_kit_drop_fits(const ev_entry *entry) {
    return !socket_entry(entry) && entry != &outcall_request_entry && entry != &outcall_request_blobs_entry &&
           entry != &outcall_request_headers_entry && entry != &io_blob_part_entry &&
           entry != &io_blob_close_entry && entry != &io_line_entry && entry != &clock_wake_entry &&
           !media_entry(entry);
}

static bool by_driver(const ev_system *system, const root_binding *binding) {
    const ev_entry *entry = club_entry_of(system, binding->kind);
    if (entry == NULL) return false;
    switch (binding->driver) {
        case ROOT_DRIVER_SOCKET: return socket_entry(entry);
        case ROOT_DRIVER_HTTPS: return outcall_fits(system, binding);
        case ROOT_DRIVER_CONSOLE: return entry == &io_line_entry;
        case ROOT_DRIVER_BLOBS: return store_fits(system, binding, entry);
        case ROOT_DRIVER_CLOCK: return clock_fits(system, binding, entry);
        case ROOT_DRIVER_MEDIA: return media_fits(system, binding, entry);
        case ROOT_DRIVER_DROP: return club_kit_drop_fits(entry);
        default: return false;
    }
}

bool club_binding_fits(const root_binding *binding) {
    const ev_system *system;
    if (binding->system >= club_application.system_count) return false;
    system = club_application.systems[binding->system];
    if (binding->driver == ROOT_DRIVER_HOOKS) {
        return club_entry_of(system, binding->kind) == &hooks_received_entry &&
               club_input_of(system, binding->kind);
    }
    if (binding->driver != ROOT_DRIVER_CLOCK && binding->kind != EV_KIND_STEP_REFUSED &&
        !club_outlet_of(system, binding->kind)) {
        return false;
    }
    if (binding->driver == ROOT_DRIVER_SOCKET && binding->system != CLUB_FRONT) return false;
    return by_driver(system, binding);
}

bool club_bound(uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        if (club_bindings[index].system == system && club_bindings[index].kind == kind) return true;
    }
    return false;
}

static uint16_t rows_in(const ev_system *system, uint16_t number, club_rows *found, uint16_t capacity) {
    uint16_t count = 0;
    for (uint16_t part = 0; part < system->subsystem_count; part++) {
        for (uint16_t slot = 0; slot < system->subsystems[part].instance_count; slot++) {
            const ev_instance *instance = &system->subsystems[part].instances[slot];
            if (instance->module != &declare_module || count >= capacity) continue;
            found[count] = (club_rows){.system = number, .state = instance->initial};
            count++;
        }
    }
    return count;
}

uint16_t club_rows_find(club_rows *found, uint16_t capacity) {
    uint16_t count = 0;
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        count = testfit_signed_u16(count + rows_in(club_application.systems[system], system, found + count,
                                           testfit_signed_u16(capacity - count)));
    }
    return count;
}
