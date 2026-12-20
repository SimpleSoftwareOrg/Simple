#include <string.h>

#include "apps/desk/app/desk_app.h"
#include "lib/mod/consolelock/catalog/consolelock_catalog.h"
#include "lib/mod/guestmon/catalog/guestmon_catalog.h"
#include "lib/rt/evplan/evplan.h"

static const ev_system desk_shim_system = {
    .name = "desk_drv_shim",
    .inbox_bytes = DESK_APP_SHIM_INBOX_BYTES,
    .inbox_inputs = DESK_APP_SHIM_INBOX_INPUTS,
};

static const ev_system *const desk_shim_systems[1] = {&desk_shim_system};

static const ev_application desk_shim_application = {
    .name = "desk_drv_shim",
    .systems = desk_shim_systems,
    .system_count = 1u,
};

static void desk_shim_set_kind(desk_app_shim *shim, uint32_t slot, const ev_entry *entry) {
    shim->kinds[slot].entry = entry;
    shim->kinds[slot].flags = EVPLAN_INPUT;
}

static void desk_shim_fill_kinds(desk_app_shim *shim) {
    desk_shim_set_kind(shim, 0u, &guestmon_pointer_move_entry);
    desk_shim_set_kind(shim, 1u, &guestmon_button_entry);
    desk_shim_set_kind(shim, 2u, &guestmon_key_entry);
    desk_shim_set_kind(shim, 3u, &guestmon_screendump_entry);
    desk_shim_set_kind(shim, 4u, &guestmon_done_entry);
    desk_shim_set_kind(shim, 5u, &guestmon_shot_done_entry);
    desk_shim_set_kind(shim, 6u, &guestmon_failed_entry);
    desk_shim_set_kind(shim, 7u, &guestmon_up_entry);
    desk_shim_set_kind(shim, 8u, &guestmon_down_entry);
    desk_shim_set_kind(shim, 9u, &guestmon_vm_event_entry);
    desk_shim_set_kind(shim, 10u, &consolelock_probe_entry);
    desk_shim_set_kind(shim, 11u, &consolelock_locked_entry);
    desk_shim_set_kind(shim, 12u, &consolelock_unlocked_entry);
}

static void desk_shim_setup_plan(desk_app_shim *shim) {
    evplan *plan = &shim->host.plan;
    plan->application = &desk_shim_application;
    plan->tables.kinds = shim->kinds;
    plan->tables.kind_cap = DESK_APP_SHIM_KINDS;
    plan->system_count = 1u;
    plan->built = true;
    plan->systems[0].first_kind[DESK_APP_GUESTMON_SCOPE] = 0u;
    plan->systems[0].scope_entries[DESK_APP_GUESTMON_SCOPE] = 10u;
    plan->systems[0].first_kind[DESK_APP_CONSOLELOCK_SCOPE] = 10u;
    plan->systems[0].scope_entries[DESK_APP_CONSOLELOCK_SCOPE] = 3u;
}

bool desk_app_shim_init(desk_app_shim *shim) {
    if (shim == NULL) {
        return false;
    }
    memset(shim, 0, sizeof *shim);
    desk_shim_fill_kinds(shim);
    desk_shim_setup_plan(shim);
    if (!evinbox_init(&shim->host.inboxes[0], &shim->host.plan, 0u, shim->inbox_mem)) {
        return false;
    }
    shim->host.open = true;
    shim->host.delivering = true;
    shim->host.free_bytes = 1u;
    shim->host.push_mark = 0u;
    shim->ready = true;
    return true;
}

evhost *desk_app_shim_host(desk_app_shim *shim) {
    return shim != NULL && shim->ready ? &shim->host : NULL;
}

bool desk_app_shim_pop(desk_app_shim *shim, evinbox_entry *out_entry) {
    if (shim == NULL || !shim->ready || out_entry == NULL) {
        return false;
    }
    return evinbox_peek(&shim->host.inboxes[0], out_entry);
}

void desk_app_shim_clear(desk_app_shim *shim) {
    if (shim != NULL && shim->ready) {
        evinbox_take(&shim->host.inboxes[0]);
    }
}
