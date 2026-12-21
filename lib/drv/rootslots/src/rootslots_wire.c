#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootslots/rootslots.h"
#include "lib/drv/rootslots/src/rootslots_internal.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

static const ev_catalog *catalog_of(const ev_system *system, uint16_t scope) {
    if (scope == EV_SCOPE_FOREIGN) return system->foreign;
    for (uint16_t index = 0; index < system->subsystem_count; index++) {
        const ev_catalog *catalog = system->subsystems[index].catalog;
        if (catalog != NULL && catalog->scope == scope) return catalog;
    }
    return NULL;
}

const ev_entry *root_entry_of(const ev_system *system, uint16_t kind) {
    const ev_catalog *catalog;
    uint16_t index = kind % EV_SCOPE_KINDS;
    if (kind == EV_KIND_STEP_REFUSED) return &ev_rt_step_refused_entry;
    if (kind == EV_KIND_STARTED) return &ev_rt_started_entry;
    catalog = kind / EV_SCOPE_KINDS == EV_SCOPE_RUNTIME ? NULL : catalog_of(system, kind / EV_SCOPE_KINDS);
    if (catalog == NULL || catalog->entries == NULL || index >= catalog->entry_count) return NULL;
    return catalog->entries[index];
}

static uint16_t kind_in_scope(const ev_system *system, uint16_t kind, const ev_entry *entry) {
    uint16_t scope = kind / EV_SCOPE_KINDS;
    uint16_t first = kind - kind % EV_SCOPE_KINDS;
    const ev_catalog *catalog = scope == EV_SCOPE_RUNTIME ? NULL : catalog_of(system, scope);
    if (catalog == NULL || catalog->entries == NULL) return EVHOST_NONE;
    for (uint16_t index = 0; index < catalog->entry_count && index < EV_SCOPE_KINDS; index++) {
        if (catalog->entries[index] == entry) return first + index;
    }
    return EVHOST_NONE;
}

bool root_slot_add(root_wiring *wiring, const root_wish *wish, uint8_t slot) {
    if (wiring->binding_count >= DRVLOOP_BINDINGS) return false;
    wiring->bindings[wiring->binding_count] = (drv_binding){.system = wish->system, .kind = wish->kind, .driver = slot};
    wiring->binding_count++;
    return true;
}

static blobs_kinds *store_known(root_wiring *wiring, const blobs_kinds *row) {
    for (uint16_t earlier = 0; earlier < wiring->store_count; earlier++) {
        blobs_kinds *known = &wiring->stores[earlier];
        if (known->system == row->system && known->stored_kind == row->stored_kind) return known;
    }
    return NULL;
}

static bool keep_store(root_wiring *wiring, const blobs_kinds *row) {
    blobs_kinds *known = store_known(wiring, row);
    if (known != NULL) {
        if (!row->stored_only) *known = *row;
        return true;
    }
    if (wiring->store_count >= BLOBS_KINDS) return false;
    wiring->stores[wiring->store_count] = *row;
    wiring->store_count++;
    return true;
}

static bool add_answer_store(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    blobs_kinds row = {.system = wish->system, .stored_only = true,
                       .stored_kind = kind_in_scope(system, wish->kind, &io_blob_stored_entry)};
    if (row.stored_kind == EVHOST_NONE) return false;
    return keep_store(wiring, &row);
}

static bool add_store(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    blobs_kinds row = {.system = wish->system, .part_kind = kind_in_scope(system, wish->kind, &io_blob_part_entry),
                       .close_kind = kind_in_scope(system, wish->kind, &io_blob_close_entry),
                       .stored_kind = kind_in_scope(system, wish->kind, &io_blob_stored_entry)};
    if (row.part_kind == EVHOST_NONE || row.close_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;
    return keep_store(wiring, &row);
}

static bool answered_by(const ev_system *system, const root_wish *wish, const ev_entry *answer) {
    if (wish->reply / EV_SCOPE_KINDS != wish->kind / EV_SCOPE_KINDS) return false;
    return root_entry_of(system, wish->reply) == answer;
}

bool root_socket_entry(const ev_entry *entry) {
    return entry == &http_send_entry || entry == &http_send_blob_entry || entry == &http_received_entry ||
           entry == &http_refused_entry || entry == &ev_rt_step_refused_entry;
}

bool root_wire_socket(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    const ev_entry *entry = root_entry_of(system, wish->kind);
    if (wish->system != wiring->sockets.system) return false;
    if (!root_socket_entry(entry)) return false;
    return root_slot_add(wiring, wish, wish->slot);
}

static const ev_entry *call_answer_of(const ev_entry *entry) {
    if (entry == &outcall_request_entry) return &outcall_answered_entry;
    if (entry == &outcall_request_blobs_entry) return &outcall_answered_blobs_entry;
    if (entry == &outcall_request_headers_entry) return &outcall_answered_headers_entry;
    return NULL;
}

static uint16_t call_scope(const https_kinds *row) {
    if (row->answered_kind != 0) return row->answered_kind / EV_SCOPE_KINDS;
    if (row->blob_request_kind != 0) return row->blob_request_kind / EV_SCOPE_KINDS;
    return row->header_request_kind / EV_SCOPE_KINDS;
}

static uint16_t *answer_slot(https_kinds *row, const ev_entry *answer) {
    if (answer == &outcall_answered_entry) return &row->answered_kind;
    if (answer == &outcall_answered_blobs_entry) return &row->blob_answered_kind;
    return &row->header_answered_kind;
}

static https_kinds *find_empty_row(root_wiring *wiring, uint16_t system, uint16_t scope, const ev_entry *answer) {
    for (uint16_t index = 0; index < wiring->call_count; index++) {
        https_kinds *row = &wiring->calls[index];
        if (row->system == system && call_scope(row) == scope && *answer_slot(row, answer) == 0) return row;
    }
    return NULL;
}

static https_kinds *allocate_call_row(root_wiring *wiring, uint16_t system) {
    https_kinds *row;
    if (wiring->call_count >= HTTPS_SYSTEMS) return NULL;
    row = &wiring->calls[wiring->call_count];
    memset(row, 0, sizeof *row);
    row->system = system;
    return row;
}

static bool call_binding_known(const root_wiring *wiring, const root_wish *known, uint16_t kind) {
    for (uint16_t index = 0; index < wiring->binding_count; index++) {
        const drv_binding *binding = &wiring->bindings[index];
        if (binding->system == known->system && binding->kind == kind && binding->driver == known->slot) return true;
    }
    return false;
}

static bool ensure_call_binding(root_wiring *wiring, const root_wish *wish, uint16_t kind) {
    root_wish added = {.system = wish->system, .kind = kind, .slot = wish->slot};
    if (call_binding_known(wiring, &added, kind)) return true;
    return root_slot_add(wiring, &added, wish->slot);
}

static bool matching_new_row(const root_wiring *wiring, uint16_t system, const root_wish *wish,
                             const ev_entry *answer) {
    uint16_t scope = wish->kind / EV_SCOPE_KINDS;
    for (uint16_t index = 0; index < wiring->call_count; index++) {
        const https_kinds *row = &wiring->calls[index];
        if (row->system != system || call_scope(row) != scope) continue;
        if (answer == &outcall_answered_blobs_entry && row->blob_request_kind == wish->kind &&
            row->blob_answered_kind == wish->reply) return true;
        if (answer == &outcall_answered_headers_entry && row->header_request_kind == wish->kind &&
            row->header_answered_kind == wish->reply) return true;
    }
    return false;
}

static bool set_call_row(https_kinds *row, const ev_system *system, const root_wish *wish,
                         const ev_entry *answer) {
    if (answer == &outcall_answered_entry) {
        row->answered_kind = wish->reply;
        row->stored_kind = kind_in_scope(system, wish->kind, &io_blob_stored_entry);
        row->settle = wish->settle;
        return row->stored_kind != EVHOST_NONE;
    }
    if (answer == &outcall_answered_blobs_entry) {
        row->blob_request_kind = wish->kind;
        row->blob_answered_kind = wish->reply;
        row->blob_reserved = 0;
    } else {
        row->header_request_kind = wish->kind;
        row->header_answered_kind = wish->reply;
        row->header_reserved = 0;
    }
    if (row->stored_kind == 0) row->stored_kind = kind_in_scope(system, wish->kind, &io_blob_stored_entry);
    return row->stored_kind != EVHOST_NONE;
}

static bool wire_blob_pair(root_wiring *wiring, const ev_system *system, const root_wish *wish, https_kinds *row) {
    uint16_t request;
    uint16_t answer;
    if (row->blob_request_kind != 0) return row->blob_answered_kind != 0;
    request = kind_in_scope(system, wish->kind, &outcall_request_blobs_entry);
    answer = kind_in_scope(system, wish->kind, &outcall_answered_blobs_entry);
    if (request == EVHOST_NONE || answer == EVHOST_NONE) return true;
    row->blob_request_kind = request;
    row->blob_answered_kind = answer;
    row->blob_reserved = 0;
    return ensure_call_binding(wiring, wish, request);
}

static bool wire_header_pair(root_wiring *wiring, const ev_system *system, const root_wish *wish, https_kinds *row) {
    uint16_t request;
    uint16_t answer;
    if (row->header_request_kind != 0) return row->header_answered_kind != 0;
    request = kind_in_scope(system, wish->kind, &outcall_request_headers_entry);
    answer = kind_in_scope(system, wish->kind, &outcall_answered_headers_entry);
    if (request == EVHOST_NONE || answer == EVHOST_NONE) return true;
    row->header_request_kind = request;
    row->header_answered_kind = answer;
    row->header_reserved = 0;
    return ensure_call_binding(wiring, wish, request);
}

static bool wire_new_call(root_wiring *wiring, const ev_system *system, const root_wish *wish,
                          const ev_entry *answer) {
    https_kinds *row;
    if (matching_new_row(wiring, wish->system, wish, answer)) {
        return ensure_call_binding(wiring, wish, wish->kind);
    }
    row = find_empty_row(wiring, wish->system, wish->kind / EV_SCOPE_KINDS, answer);
    if (row == NULL) row = allocate_call_row(wiring, wish->system);
    if (row == NULL) return false;
    if (!add_answer_store(wiring, system, wish) || !set_call_row(row, system, wish, answer)) return false;
    if (row == &wiring->calls[wiring->call_count]) wiring->call_count++;
    return ensure_call_binding(wiring, wish, wish->kind);
}

static bool wire_base_call(root_wiring *wiring, const ev_system *system, const root_wish *wish,
                           const ev_entry *answer) {
    https_kinds *row = find_empty_row(wiring, wish->system, wish->kind / EV_SCOPE_KINDS, answer);
    if (row == NULL) row = allocate_call_row(wiring, wish->system);
    if (row == NULL) return false;
    if (!add_answer_store(wiring, system, wish) || !set_call_row(row, system, wish, answer)) return false;
    if (row == &wiring->calls[wiring->call_count]) wiring->call_count++;
    if (!wire_blob_pair(wiring, system, wish, row) || !wire_header_pair(wiring, system, wish, row)) return false;
    return root_slot_add(wiring, wish, wish->slot);
}

bool root_wire_call(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    const ev_entry *answer = call_answer_of(root_entry_of(system, wish->kind));
    if (answer == NULL || !answered_by(system, wish, answer)) return false;
    if (answer != &outcall_answered_entry) return wire_new_call(wiring, system, wish, answer);
    return wire_base_call(wiring, system, wish, answer);
}

bool root_wire_store(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    const ev_entry *entry = root_entry_of(system, wish->kind);
    if (entry != &io_blob_part_entry && entry != &io_blob_close_entry) return false;
    if (!answered_by(system, wish, &io_blob_stored_entry)) return false;
    if (!add_store(wiring, system, wish)) return false;
    return root_slot_add(wiring, wish, wish->slot);
}

bool root_wire_console(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    if (root_entry_of(system, wish->kind) != &io_line_entry) return false;
    return root_slot_add(wiring, wish, wish->slot);
}

static uint16_t row_scope(const drvclock_binding *row) {
    uint16_t kind = row->tick_kind != 0 ? row->tick_kind : row->wake_kind;
    return kind / EV_SCOPE_KINDS;
}

static drvclock_binding *clock_row(root_wiring *wiring, const root_wish *wish) {
    uint16_t scope = wish->kind / EV_SCOPE_KINDS;
    drvclock_binding *row;
    for (uint16_t index = 0; index < wiring->tick_count; index++) {
        row = &wiring->clocks[index];
        if (row->system == wish->system && row_scope(row) == scope) return row;
    }
    if (wiring->tick_count >= DRVCLOCK_BINDINGS) return NULL;
    row = &wiring->clocks[wiring->tick_count];
    *row = (drvclock_binding){.system = wish->system};
    wiring->tick_count++;
    return row;
}

static bool wire_tick(root_wiring *wiring, const root_wish *wish) {
    drvclock_binding *row = clock_row(wiring, wish);
    if (row == NULL || row->tick_kind != 0) return false;
    row->tick_kind = wish->kind;
    return true;
}

static bool wire_wake(root_wiring *wiring, const root_wish *wish) {
    drvclock_binding *row = clock_row(wiring, wish);
    if (row == NULL || row->wake_kind != 0) return false;
    row->wake_kind = wish->kind;
    return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);
}

bool root_wire_clock(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    const ev_entry *entry = root_entry_of(system, wish->kind);
    if (wish->slot != ROOT_SLOT_CLOCK) return false;
    if (entry == &clock_wake_entry) return wire_wake(wiring, wish);
    if (entry == &ev_rt_step_refused_entry) return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);
    if (entry != &clock_tick_entry) return false;
    return wire_tick(wiring, wish);
}

static bool ticking(const root_wiring *wiring, uint16_t system) {
    for (uint16_t index = 0; index < wiring->tick_count; index++) {
        if (wiring->clocks[index].system == system && wiring->clocks[index].tick_kind != 0) return true;
    }
    return false;
}

static bool lone_wake(const root_wiring *wiring, uint16_t *system, uint16_t *kind) {
    for (uint16_t index = 0; index < wiring->tick_count; index++) {
        const drvclock_binding *row = &wiring->clocks[index];
        if (row->tick_kind != 0) continue;
        *system = row->system;
        *kind = row->wake_kind;
        return true;
    }
    return false;
}

static bool lone_refusal(const root_wiring *wiring, uint16_t *system, uint16_t *kind) {
    for (uint16_t index = 0; index < wiring->binding_count; index++) {
        const drv_binding *binding = &wiring->bindings[index];
        if (binding->driver != ROOT_SLOT_CLOCK || binding->kind != EV_KIND_STEP_REFUSED) continue;
        if (ticking(wiring, binding->system)) continue;
        *system = binding->system;
        *kind = binding->kind;
        return true;
    }
    return false;
}

bool root_clock_misfit(const root_wiring *wiring, uint16_t *system, uint16_t *kind) {
    if (lone_wake(wiring, system, kind)) return true;
    return lone_refusal(wiring, system, kind);
}
