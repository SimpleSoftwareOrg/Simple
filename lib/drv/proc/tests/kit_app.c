#include <stddef.h>
#include <stdint.h>

#include "lib/drv/proc/tests/kit.h"

static const ev_field kit_ask_start_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(kit_ask, starts), .count = 1},
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(kit_ask, run_id), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(kit_ask, wall_limit_ms), .count = 1},
    {.name = "choice", .scalar = EV_U8, .offset = offsetof(kit_ask, choice), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(kit_ask, reserved), .count = 3},
};

static const ev_field kit_ask_kill_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(proc_kill_wanted, starts), .count = 1},
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(proc_kill_wanted, run_id), .count = 1},
    {.name = "grace_ms", .scalar = EV_U32, .offset = offsetof(proc_kill_wanted, grace_ms), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(proc_kill_wanted, reason), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(proc_kill_wanted, reserved), .count = 3},
};

static const ev_entry kit_ask_start_entry = {
    .name = "lab.ask_start", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(kit_ask), .fields = kit_ask_start_fields, .field_count = 5};
static const ev_entry kit_ask_kill_entry = {
    .name = "lab.ask_kill", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(proc_kill_wanted), .fields = kit_ask_kill_fields, .field_count = 5};

static const ev_emit kit_emits_start[] = {{.kind = KIT_OUT_START, .most = 1, .entry = &proc_start_wanted_entry}};
static const ev_emit kit_emits_kill[] = {{.kind = KIT_OUT_KILL, .most = 1, .entry = &proc_kill_wanted_entry}};

static const ev_handler kit_handlers[] = {
    {KIT_ASK_START, sizeof(kit_ask), &kit_ask_start_entry, kit_on_ask, kit_emits_start, 1},
    {KIT_ASK_KILL, sizeof(proc_kill_wanted), &kit_ask_kill_entry, kit_on_ask, kit_emits_kill, 1},
    {KIT_IN_STARTED, sizeof(proc_started), &proc_started_entry, kit_on_answer, NULL, 0},
    {KIT_IN_EXITED, sizeof(proc_exited), &proc_exited_entry, kit_on_answer, NULL, 0},
    {KIT_IN_KILLED, sizeof(proc_killed), &proc_killed_entry, kit_on_answer, NULL, 0},
    {KIT_IN_TIMED_OUT, sizeof(proc_timed_out), &proc_timed_out_entry, kit_on_answer, NULL, 0},
    {KIT_IN_UNKNOWN, sizeof(proc_unknown), &proc_unknown_entry, kit_on_answer, NULL, 0},
    {KIT_IN_REFUSED, sizeof(proc_start_refused), &proc_start_refused_entry, kit_on_answer, NULL, 0},
    {KIT_IN_OUTPUT, sizeof(proc_output_stored), &proc_output_stored_entry, kit_on_answer, NULL, 0},
    {KIT_IN_BLOB_STORED, sizeof(io_blob_stored), &io_blob_stored_entry, kit_on_answer, NULL, 0},
};

static const ev_fold kit_folds[] = {
    {KIT_IN_STARTED, sizeof(proc_started), &proc_started_entry, proc_kit_fold},
    {KIT_IN_EXITED, sizeof(proc_exited), &proc_exited_entry, proc_kit_fold},
    {KIT_IN_KILLED, sizeof(proc_killed), &proc_killed_entry, proc_kit_fold},
    {KIT_IN_TIMED_OUT, sizeof(proc_timed_out), &proc_timed_out_entry, proc_kit_fold},
    {KIT_IN_UNKNOWN, sizeof(proc_unknown), &proc_unknown_entry, proc_kit_fold},
    {KIT_IN_REFUSED, sizeof(proc_start_refused), &proc_start_refused_entry, proc_kit_fold},
    {KIT_IN_OUTPUT, sizeof(proc_output_stored), &proc_output_stored_entry, proc_kit_fold},
    {KIT_IN_BLOB_STORED, sizeof(io_blob_stored), &io_blob_stored_entry, proc_kit_fold},
};

static const ev_selector kit_selectors[] = {
    {.name = "lab.log", .offset = 0, .bytes = sizeof(kit_lab_state), .folds = kit_folds,
     .fold_count = sizeof kit_folds / sizeof kit_folds[0]},
};

static const ev_module kit_module = {
    .name = "lab.mod",
    .handlers = kit_handlers,
    .handler_count = sizeof kit_handlers / sizeof kit_handlers[0],
    .selectors = kit_selectors,
    .selector_count = 1,
    .state_bytes = sizeof(kit_lab_state),
};

static const ev_entry *const kit_entries[] = {
    &kit_ask_start_entry,
    &kit_ask_kill_entry,
    &proc_start_wanted_entry,
    &proc_kill_wanted_entry,
    &proc_started_entry,
    &proc_exited_entry,
    &proc_killed_entry,
    &proc_timed_out_entry,
    &proc_unknown_entry,
    &proc_start_refused_entry,
    &proc_output_stored_entry,
    &io_blob_stored_entry,
};

static const ev_catalog *const kit_libraries[] = {&proc_library, &io_library};

static const ev_catalog kit_catalog = {
    .name = "host.lab",
    .scope = 1,
    .entries = kit_entries,
    .entry_count = sizeof kit_entries / sizeof kit_entries[0],
    .libraries = kit_libraries,
    .library_count = 2,
};

static const ev_instance kit_instances[] = {
    {.module = &kit_module, .state = &kit_lab_mem, .state_bytes = sizeof kit_lab_mem},
};

static const ev_subsystem kit_subsystems[] = {
    {.name = "lab", .catalog = &kit_catalog, .instances = kit_instances, .instance_count = 1},
};

static const ev_kind_ref kit_inputs[] = {
    {KIT_ASK_START, &kit_ask_start_entry},
    {KIT_ASK_KILL, &kit_ask_kill_entry},
    {KIT_IN_STARTED, &proc_started_entry},
    {KIT_IN_EXITED, &proc_exited_entry},
    {KIT_IN_KILLED, &proc_killed_entry},
    {KIT_IN_TIMED_OUT, &proc_timed_out_entry},
    {KIT_IN_UNKNOWN, &proc_unknown_entry},
    {KIT_IN_REFUSED, &proc_start_refused_entry},
    {KIT_IN_OUTPUT, &proc_output_stored_entry},
    {KIT_IN_BLOB_STORED, &io_blob_stored_entry},
};

static const ev_kind_ref kit_outlets[] = {
    {KIT_OUT_START, &proc_start_wanted_entry},
    {KIT_OUT_KILL, &proc_kill_wanted_entry},
};

static const ev_system kit_system = {
    .name = "host",
    .subsystems = kit_subsystems,
    .subsystem_count = 1,
    .inputs = kit_inputs,
    .input_count = sizeof kit_inputs / sizeof kit_inputs[0],
    .outlets = kit_outlets,
    .outlet_count = sizeof kit_outlets / sizeof kit_outlets[0],
    .step_bytes = 131072,
    .inbox_bytes = 16384,
    .inbox_inputs = 64,
};

static const ev_system *const kit_systems[] = {&kit_system};

const ev_application kit_app = {
    .name = "labapp",
    .systems = kit_systems,
    .system_count = 1,
};
