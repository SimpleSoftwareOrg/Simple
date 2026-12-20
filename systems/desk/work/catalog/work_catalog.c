#include "systems/desk/work/catalog/work_catalog.h"

static const ev_entry *const work_entries[] = {
    &work_playbook_loaded_entry,
    &work_run_wanted_entry,
    &work_run_started_entry,
    &work_step_started_entry,
    &work_step_ended_entry,
    &work_verify_asked_entry,
    &work_verify_answered_entry,
    &work_gate_opened_entry,
    &work_gate_refused_entry,
    &work_run_ended_entry,
    &work_rejected_entry,
    &work_tick_entry,
    &work_typed_content_entry,
    &work_preview_fields_entry,
    &work_preview_asked_entry,
    &work_preview_ended_entry,
    &work_gate_result_entry,
    &work_readback_loaded_entry,
    &work_readback_started_entry,
    &work_readback_address_entry,
    &work_readback_ended_entry,
};

const ev_catalog work_catalog = {
    .name = "desk.work",
    .scope = WORK_SCOPE,
    .entries = work_entries,
    .entry_count = sizeof work_entries / sizeof work_entries[0],
};
