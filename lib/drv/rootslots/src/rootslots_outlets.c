#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootslots/rootslots.h"
#include "lib/drv/rootslots/src/rootslots_internal.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/export/catalog/export_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/upload/catalog/upload_catalog.h"

static uint16_t input_of(const ev_system *system, const ev_entry *entry) {
    for (uint16_t index = 0; index < system->input_count; index++) {
        if (system->inputs[index].entry == entry) return system->inputs[index].kind;
    }
    return EVHOST_NONE;
}

static uint16_t outlet_of(const ev_system *system, const ev_entry *entry) {
    for (uint16_t index = 0; index < system->outlet_count; index++) {
        if (system->outlets[index].entry == entry) return system->outlets[index].kind;
    }
    return EVHOST_NONE;
}

bool root_wire_front(root_wiring *wiring, const ev_system *front, uint16_t index) {
    sock_kinds *kinds = &wiring->sockets;
    kinds->system = index;
    kinds->received_kind = input_of(front, &http_received_entry);
    kinds->refused_kind = input_of(front, &http_refused_entry);
    kinds->closed_kind = input_of(front, &http_closed_entry);
    kinds->send_blob_kind = outlet_of(front, &http_send_blob_entry);
    return kinds->received_kind != EVHOST_NONE && kinds->refused_kind != EVHOST_NONE &&
           kinds->closed_kind != EVHOST_NONE;
}

static bool media_entry(const ev_entry *entry) {
    const ev_entry *const all[] = {&upload_asked_entry, &upload_finished_entry, &upload_sent_entry, &upload_answer_entry,
                                   &upload_serve_entry, &upload_revoked_entry,  &upload_sweep_entry};
    for (size_t index = 0; index < sizeof all / sizeof all[0]; index++) {
        if (all[index] == entry) return true;
    }
    return false;
}

static bool own_seen(const ev_system *system, const ev_entry *entry) {
    uint16_t kind = input_of(system, entry);
    return kind != EVHOST_NONE && outlet_of(system, entry) == kind;
}

static bool media_fits(const ev_system *system) {
    const ev_entry *const own[] = {&upload_asked_entry, &upload_sent_entry, &upload_finished_entry};
    const ev_entry *const heard[] = {&upload_answer_entry, &upload_serve_entry, &upload_revoked_entry, &upload_sweep_entry};
    for (size_t index = 0; index < sizeof own / sizeof own[0]; index++) {
        if (!own_seen(system, own[index])) return false;
    }
    for (size_t index = 0; index < sizeof heard / sizeof heard[0]; index++) {
        if (outlet_of(system, heard[index]) == EVHOST_NONE) return false;
    }
    return true;
}

bool root_media_bound(const root_wiring *wiring) {
    return wiring->media.asked_kind != 0;
}

bool root_wire_media(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    const ev_entry *entry = root_entry_of(system, wish->kind);
    if (!media_entry(entry) && entry != &ev_rt_step_refused_entry) return false;
    if (root_media_bound(wiring) && wiring->media.system != wish->system) return false;
    if (!media_fits(system)) return false;
    wiring->media = (mserve_kinds){.system = wish->system, .asked_kind = input_of(system, &upload_asked_entry),
                                   .sent_kind = input_of(system, &upload_sent_entry),
                                   .answer_kind = outlet_of(system, &upload_answer_entry),
                                   .serve_kind = outlet_of(system, &upload_serve_entry),
                                   .revoked_kind = outlet_of(system, &upload_revoked_entry),
                                   .finished_kind = input_of(system, &upload_finished_entry),
                                   .sweep_kind = outlet_of(system, &upload_sweep_entry)};
    return root_slot_add(wiring, wish, wish->slot);
}

bool root_exports_bound(const root_wiring *wiring) {
    return wiring->exports.write_kind != 0;
}

static bool export_entry(const ev_entry *entry) {
    return entry == &export_write_entry || entry == &export_drop_entry;
}

bool root_wire_exports(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    exports_kinds kinds = {.system = wish->system, .write_kind = outlet_of(system, &export_write_entry),
                           .written_kind = input_of(system, &export_written_entry),
                           .drop_kind = outlet_of(system, &export_drop_entry)};
    if (!export_entry(root_entry_of(system, wish->kind))) return false;
    if (root_exports_bound(wiring) && wiring->exports.system != wish->system) return false;
    if (kinds.write_kind == EVHOST_NONE || kinds.written_kind == EVHOST_NONE || kinds.drop_kind == EVHOST_NONE) return false;
    wiring->exports = kinds;
    return root_slot_add(wiring, wish, wish->slot);
}

static bool driven_entry(const ev_entry *entry) {
    return entry == &outcall_request_entry || entry == &outcall_request_blobs_entry ||
           entry == &outcall_request_headers_entry || entry == &io_blob_part_entry ||
           entry == &io_blob_close_entry || entry == &io_line_entry || entry == &clock_wake_entry ||
           root_socket_entry(entry) || media_entry(entry) || export_entry(entry);
}

static bool front_kind(const root_wiring *wiring, const root_wish *wish) {
    const sock_kinds *kinds = &wiring->sockets;
    if (wish->system != kinds->system) return false;
    return wish->kind == kinds->received_kind || wish->kind == kinds->refused_kind || wish->kind == kinds->closed_kind;
}

bool root_wire_drop(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    const ev_entry *entry = root_entry_of(system, wish->kind);
    if (entry == NULL || driven_entry(entry) || front_kind(wiring, wish)) return false;
    return root_slot_add(wiring, wish, wish->slot);
}

static bool bound(const root_wiring *wiring, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < wiring->binding_count; index++) {
        if (wiring->bindings[index].system == system && wiring->bindings[index].kind == kind) return true;
    }
    return false;
}

bool root_unbound_outlet(const root_wiring *wiring, const ev_application *application, uint16_t *system,
                         uint16_t *kind) {
    for (uint16_t index = 0; index < application->system_count; index++) {
        const ev_system *found = application->systems[index];
        for (uint16_t outlet = 0; outlet < found->outlet_count; outlet++) {
            uint16_t outlet_kind = found->outlets[outlet].kind;
            if (outlet_kind == EV_KIND_STEP_REFUSED || bound(wiring, index, outlet_kind)) continue;
            *system = index;
            *kind = outlet_kind;
            return true;
        }
    }
    return false;
}
