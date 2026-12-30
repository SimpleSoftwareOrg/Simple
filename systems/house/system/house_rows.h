#ifndef SYSTEMS_HOUSE_SYSTEM_HOUSE_ROWS_H
#define SYSTEMS_HOUSE_SYSTEM_HOUSE_ROWS_H

#include <stddef.h>

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/upload/catalog/upload_catalog.h"
#include "systems/house/cases/cases_ask/cases_ask.h"
#include "systems/house/cases/cases_audit/cases_audit.h"
#include "systems/house/cases/cases_due/cases_due.h"
#include "systems/house/cases/cases_file/cases_file.h"
#include "systems/house/cases/cases_gate/cases_gate.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_media/cases_media.h"
#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_ask/knowhow_ask.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/house/knowhow/knowhow_status/knowhow_status.h"
#include "systems/house/knowhow/knowhow_store/knowhow_store.h"
#include "systems/house/knowhow/knowhow_tally/knowhow_tally.h"
#include "systems/house/shared/house_roles/house_roles.h"
#include "systems/house/system/house_states.h"
#include "systems/house/system/house_system.h"

static const declare_state house_knowhow_declare_initial = {
    .table = {.tools = knowhow_rows, .tool_count = KNOWHOW_TOOLS},
    .progress = {.own = {.system = HOUSE_SYSTEM_NUMBER, .slot = HOUSE_KNOWHOW_SLOT}}};

static const declare_state house_cases_declare_initial = {
    .table = {.tools = cases_rows, .tool_count = CASES_TOOLS},
    .progress = {.own = {.system = HOUSE_SYSTEM_NUMBER, .slot = HOUSE_CASES_SLOT}}};

static const ev_instance house_knowhow_instances[HOUSE_KNOWHOW_INSTANCES] = {
    {.module = &knowhow_tally_module, .state = HOUSE_LINKED ? &house_memory.knowhow_tally : NULL, .state_bytes = sizeof(knowhow_tally_state)},
    {.module = &knowhow_keep_module, .state = HOUSE_LINKED ? &house_memory.knowhow_keep : NULL, .state_bytes = sizeof(knowhow_keep_state)},
    {.module = &knowhow_status_module},
    {.module = &knowhow_ask_module},
    {.module = &declare_module, .state = HOUSE_LINKED ? &house_memory.knowhow_declare : NULL, .initial = &house_knowhow_declare_initial,
     .state_bytes = sizeof(declare_state)},
    {.module = &call_6_module, .state = HOUSE_LINKED ? &house_memory.knowhow_call : NULL, .state_bytes = sizeof(call_state)},
    {.module = &knowhow_store_module, .state = HOUSE_LINKED ? &house_memory.knowhow_store : NULL, .state_bytes = sizeof(knowhow_store_state)},
};

static const ev_instance house_cases_instances[HOUSE_CASES_INSTANCES] = {
    {.module = &cases_keep_module, .state = HOUSE_LINKED ? &house_memory.cases_keep : NULL, .state_bytes = sizeof(cases_keep_state)},
    {.module = &cases_file_module, .state = HOUSE_LINKED ? &house_memory.cases_file : NULL, .state_bytes = sizeof(cases_file_state)},
    {.module = &cases_media_module, .state = HOUSE_LINKED ? &house_memory.cases_media : NULL, .state_bytes = sizeof(cases_media_state)},
    {.module = &cases_audit_module, .state = HOUSE_LINKED ? &house_memory.cases_audit : NULL, .state_bytes = sizeof(cases_audit_state)},
    {.module = &cases_ask_module},
    {.module = &cases_gate_module},
    {.module = &cases_due_module, .state = HOUSE_LINKED ? &house_memory.cases_due : NULL, .state_bytes = sizeof(cases_due_state)},
    {.module = &declare_module, .state = HOUSE_LINKED ? &house_memory.cases_declare : NULL, .initial = &house_cases_declare_initial,
     .state_bytes = sizeof(declare_state)},
    {.module = &call_6_module, .state = HOUSE_LINKED ? &house_memory.cases_call : NULL, .state_bytes = sizeof(call_state)},
};

static const ev_instance house_shared[HOUSE_SHARED_INSTANCES] = {
    {.module = &house_roles_module, .state = HOUSE_LINKED ? &house_memory.shared_roles : NULL, .state_bytes = sizeof(house_roles_state)},
};

static const ev_subsystem house_subsystems[] = {
    {.name = "knowhow", .catalog = &knowhow_catalog, .instances = house_knowhow_instances,
     .instance_count = HOUSE_KNOWHOW_INSTANCES},
    {.name = "cases", .catalog = &cases_catalog, .instances = house_cases_instances, .instance_count = HOUSE_CASES_INSTANCES},
};

static const ev_kind_ref house_inputs[] = {
    {KNOWHOW_CLOCK_TICK, &clock_tick_entry},
    {KNOWHOW_IO_BLOB_STORED, &io_blob_stored_entry},
    {CASES_CLOCK_TICK, &clock_tick_entry},
    {CASES_UPLOAD_ASKED, &upload_asked_entry},
    {CASES_UPLOAD_FINISHED, &upload_finished_entry},
    {CASES_UPLOAD_SENT, &upload_sent_entry},
};

static const ev_kind_ref house_outlets[] = {
    {KNOWHOW_CLOCK_WAKE, &clock_wake_entry},
    {KNOWHOW_IO_BLOB_PART, &io_blob_part_entry},
    {KNOWHOW_IO_BLOB_CLOSE, &io_blob_close_entry},
    {CASES_CLOCK_WAKE, &clock_wake_entry},
    {CASES_UPLOAD_ASKED, &upload_asked_entry},
    {CASES_UPLOAD_FINISHED, &upload_finished_entry},
    {CASES_UPLOAD_SENT, &upload_sent_entry},
    {CASES_UPLOAD_ANSWER, &upload_answer_entry},
    {CASES_UPLOAD_SERVE, &upload_serve_entry},
    {CASES_UPLOAD_REVOKED, &upload_revoked_entry},
    {CASES_UPLOAD_SWEEP, &upload_sweep_entry},
};

#endif
