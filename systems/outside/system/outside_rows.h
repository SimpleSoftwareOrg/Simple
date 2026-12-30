#ifndef SYSTEMS_OUTSIDE_SYSTEM_OUTSIDE_ROWS_H
#define SYSTEMS_OUTSIDE_SYSTEM_OUTSIDE_ROWS_H

#include <stddef.h>

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/d1/d1_request/d1_request.h"
#include "systems/outside/d1/d1_seen/d1_seen.h"
#include "systems/outside/d1/d1_sync/d1_sync.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_parse_lines/icash_parse_lines.h"
#include "systems/outside/icash/icash_parse_menu/icash_parse_menu.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"
#include "systems/outside/icash/icash_request/icash_request.h"
#include "systems/outside/icash/icash_seen/icash_seen.h"
#include "systems/outside/icash/icash_sync/icash_sync.h"
#include "systems/outside/shared/outside_money/outside_money.h"
#include "systems/outside/shared/outside_status/outside_status.h"
#include "systems/outside/shared/outside_steady/outside_steady.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/sync/sync_ask/sync_ask.h"
#include "systems/outside/sync/sync_view/sync_view.h"
#include "systems/outside/system/outside_states.h"
#include "systems/outside/system/outside_system.h"
#include "systems/outside/viva/catalog/viva_catalog.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"
#include "systems/outside/viva/viva_request/viva_request.h"
#include "systems/outside/viva/viva_sync/viva_sync.h"

static const ev_bind outside_run_wanted_binds[] = {{0, SYNC_RUN_WANTED}};

static const outcall_state outside_outcall_initial = {.blobs = {.system = OUTSIDE_SYSTEM_NUMBER}};

static const declare_state outside_sync_declare_initial = {
    .table = {.tools = sync_rows, .tool_count = SYNC_TOOLS},
    .progress = {.own = {.system = OUTSIDE_SYSTEM_NUMBER, .slot = OUTSIDE_SYNC_SLOT}}};

static const ev_instance outside_shared[OUTSIDE_SHARED_INSTANCES] = {
    {.module = &outside_venue_module, .state = OUTSIDE_LINKED ? &outside_memory.shared_venue : NULL, .state_bytes = sizeof(outside_venue_state)},
    {.module = &outside_money_module, .state = OUTSIDE_LINKED ? &outside_memory.shared_money : NULL, .state_bytes = sizeof(outside_money_state)},
    {.module = &outside_status_module, .state = OUTSIDE_LINKED ? &outside_memory.shared_status : NULL,
     .state_bytes = sizeof(outside_status_state)},
};

static const ev_instance outside_icash_instances[OUTSIDE_ICASH_INSTANCES] = {
    {.module = &icash_sync_module, .state = OUTSIDE_LINKED ? &outside_memory.icash_sync : NULL, .state_bytes = sizeof(icash_sync_state),
     .binds = outside_run_wanted_binds, .bind_count = sizeof outside_run_wanted_binds / sizeof outside_run_wanted_binds[0]},
    {.module = &icash_request_module, .state = OUTSIDE_LINKED ? &outside_memory.icash_request : NULL,
     .state_bytes = sizeof(icash_request_state)},
    {.module = &icash_parse_menu_module, .state = OUTSIDE_LINKED ? &outside_memory.icash_menu : NULL, .state_bytes = sizeof(icash_parse_menu_state)},
    {.module = &icash_parse_receipts_module, .state = OUTSIDE_LINKED ? &outside_memory.icash_receipts : NULL,
     .state_bytes = sizeof(icash_parse_receipts_state)},
    {.module = &outcall_module, .state = OUTSIDE_LINKED ? &outside_memory.icash_outcall : NULL, .initial = &outside_outcall_initial,
     .state_bytes = sizeof(outcall_state)},
    {.module = &icash_seen_module, .state = OUTSIDE_LINKED ? &outside_memory.icash_seen : NULL, .state_bytes = sizeof(icash_seen_state),
     .binds = outside_run_wanted_binds, .bind_count = sizeof outside_run_wanted_binds / sizeof outside_run_wanted_binds[0]},
    {.module = &icash_parse_lines_module, .state = OUTSIDE_LINKED ? &outside_memory.icash_lines : NULL,
     .state_bytes = sizeof(icash_parse_lines_state)},
};

static const ev_instance outside_d1_instances[OUTSIDE_D1_INSTANCES] = {
    {.module = &d1_sync_module, .state = OUTSIDE_LINKED ? &outside_memory.d1_sync : NULL, .state_bytes = sizeof(d1_sync_state),
     .binds = outside_run_wanted_binds, .bind_count = sizeof outside_run_wanted_binds / sizeof outside_run_wanted_binds[0]},
    {.module = &d1_request_module},
    {.module = &d1_parse_module, .state = OUTSIDE_LINKED ? &outside_memory.d1_parse : NULL, .state_bytes = sizeof(d1_parse_state)},
    {.module = &outcall_module, .state = OUTSIDE_LINKED ? &outside_memory.d1_outcall : NULL, .initial = &outside_outcall_initial,
     .state_bytes = sizeof(outcall_state)},
    {.module = &d1_seen_module, .state = OUTSIDE_LINKED ? &outside_memory.d1_seen : NULL, .state_bytes = sizeof(d1_seen_state),
     .binds = outside_run_wanted_binds, .bind_count = sizeof outside_run_wanted_binds / sizeof outside_run_wanted_binds[0]},
};

static const ev_instance outside_viva_instances[OUTSIDE_VIVA_INSTANCES] = {
    {.module = &viva_sync_module, .state = OUTSIDE_LINKED ? &outside_memory.viva_sync : NULL, .state_bytes = sizeof(viva_sync_state),
     .binds = outside_run_wanted_binds, .bind_count = sizeof outside_run_wanted_binds / sizeof outside_run_wanted_binds[0]},
    {.module = &viva_request_module},
    {.module = &viva_parse_module, .state = OUTSIDE_LINKED ? &outside_memory.viva_parse : NULL, .state_bytes = sizeof(viva_parse_state)},
    {.module = &outcall_module, .state = OUTSIDE_LINKED ? &outside_memory.viva_outcall : NULL, .initial = &outside_outcall_initial,
     .state_bytes = sizeof(outcall_state)},
};

static const ev_instance outside_sync_instances[OUTSIDE_SYNC_INSTANCES] = {
    {.module = &sync_ask_module},
    {.module = &sync_view_module},
    {.module = &declare_module, .state = OUTSIDE_LINKED ? &outside_memory.sync_declare : NULL, .initial = &outside_sync_declare_initial,
     .state_bytes = sizeof(declare_state)},
    {.module = &call_3_module, .state = OUTSIDE_LINKED ? &outside_memory.sync_call : NULL, .state_bytes = sizeof(call_state)},
};

static const ev_subsystem outside_subsystems[] = {
    {.name = "icash", .catalog = &icash_catalog, .instances = outside_icash_instances,
     .instance_count = OUTSIDE_ICASH_INSTANCES},
    {.name = "d1", .catalog = &d1_catalog, .instances = outside_d1_instances, .instance_count = OUTSIDE_D1_INSTANCES},
    {.name = "viva", .catalog = &viva_catalog, .instances = outside_viva_instances,
     .instance_count = OUTSIDE_VIVA_INSTANCES},
    {.name = "sync", .catalog = &sync_catalog, .instances = outside_sync_instances,
     .instance_count = OUTSIDE_SYNC_INSTANCES},
};

static const ev_kind_ref outside_inputs[OUTSIDE_INPUT_COUNT] = {
    {ICASH_CLOCK_TICK, &clock_tick_entry},         {D1_CLOCK_TICK, &clock_tick_entry},
    {VIVA_CLOCK_TICK, &clock_tick_entry},          {SYNC_CLOCK_TICK, &clock_tick_entry},
    {ICASH_OUTCALL_ANSWERED, &outcall_answered_entry}, {D1_OUTCALL_ANSWERED, &outcall_answered_entry},
    {VIVA_OUTCALL_ANSWERED, &outcall_answered_entry},  {ICASH_IO_BLOB_STORED, &io_blob_stored_entry},
    {D1_IO_BLOB_STORED, &io_blob_stored_entry},        {VIVA_IO_BLOB_STORED, &io_blob_stored_entry},
    {ICASH_TILLS_SET, &icash_tills_set_entry},         {D1_BRANDS_SET, &d1_brands_set_entry},
    {VIVA_CONFIG_SET, &viva_config_set_entry},         {VIVA_ACCOUNT_SET, &viva_account_set_entry},
    {D1_IMAGE_BASE_SET, &d1_image_base_set_entry},
};

static const ev_kind_ref outside_outlets[OUTSIDE_OUTLET_COUNT] = {
    {ICASH_OUTCALL_REQUEST, &outcall_request_entry},
    {D1_OUTCALL_REQUEST, &outcall_request_entry},
    {VIVA_OUTCALL_REQUEST, &outcall_request_entry},
    {ICASH_CLOCK_WAKE, &clock_wake_entry},
    {D1_CLOCK_WAKE, &clock_wake_entry},
    {VIVA_CLOCK_WAKE, &clock_wake_entry},
    {SYNC_CLOCK_WAKE, &clock_wake_entry},
};

#endif
