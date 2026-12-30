#include "systems/demo_tally/system/tally_export.h"

#include "systems/demo_tally/system/tally_file.h"

const evgraft_export simple_system = {
    .contract = EVGRAFT_CONTRACT,
    .head_bytes = EVGRAFT_HEAD_BYTES,
    .entry_bytes = EVGRAFT_ENTRY_BYTES,
    .field_bytes = EVGRAFT_FIELD_BYTES,
    .catalog_bytes = EVGRAFT_CATALOG_BYTES,
    .handler_bytes = EVGRAFT_HANDLER_BYTES,
    .emit_bytes = EVGRAFT_EMIT_BYTES,
    .fold_bytes = EVGRAFT_FOLD_BYTES,
    .read_bytes = EVGRAFT_READ_BYTES,
    .selector_bytes = EVGRAFT_SELECTOR_BYTES,
    .module_bytes = EVGRAFT_MODULE_BYTES,
    .bind_bytes = EVGRAFT_BIND_BYTES,
    .instance_bytes = EVGRAFT_INSTANCE_BYTES,
    .subsystem_bytes = EVGRAFT_SUBSYSTEM_BYTES,
    .kind_ref_bytes = EVGRAFT_KIND_REF_BYTES,
    .system_bytes = EVGRAFT_SYSTEM_BYTES,
    .out_bytes = EVGRAFT_OUT_BYTES,
    .view_bytes = EVGRAFT_VIEW_BYTES,
    .system = &tally_file_system,
};
