#ifndef LIB_RT_EVGRAFT_EVGRAFT_EXPORT_H
#define LIB_RT_EVGRAFT_EVGRAFT_EXPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    EVGRAFT_CONTRACT = 2,
    EVGRAFT_HEAD_BYTES = sizeof(ev_head),
    EVGRAFT_ENTRY_BYTES = sizeof(ev_entry),
    EVGRAFT_FIELD_BYTES = sizeof(ev_field),
    EVGRAFT_CATALOG_BYTES = sizeof(ev_catalog),
    EVGRAFT_HANDLER_BYTES = sizeof(ev_handler),
    EVGRAFT_EMIT_BYTES = sizeof(ev_emit),
    EVGRAFT_FOLD_BYTES = sizeof(ev_fold),
    EVGRAFT_READ_BYTES = sizeof(ev_read),
    EVGRAFT_SELECTOR_BYTES = sizeof(ev_selector),
    EVGRAFT_MODULE_BYTES = sizeof(ev_module),
    EVGRAFT_BIND_BYTES = sizeof(ev_bind),
    EVGRAFT_INSTANCE_BYTES = sizeof(ev_instance),
    EVGRAFT_SUBSYSTEM_BYTES = sizeof(ev_subsystem),
    EVGRAFT_KIND_REF_BYTES = sizeof(ev_kind_ref),
    EVGRAFT_SYSTEM_BYTES = sizeof(ev_system),
    EVGRAFT_OUT_BYTES = sizeof(ev_out),
    EVGRAFT_VIEW_BYTES = sizeof(ev_view)
};

typedef struct evgraft_export {
    uint32_t contract;
    uint32_t head_bytes;
    uint32_t entry_bytes;
    uint32_t field_bytes;
    uint32_t catalog_bytes;
    uint32_t handler_bytes;
    uint32_t emit_bytes;
    uint32_t fold_bytes;
    uint32_t read_bytes;
    uint32_t selector_bytes;
    uint32_t module_bytes;
    uint32_t bind_bytes;
    uint32_t instance_bytes;
    uint32_t subsystem_bytes;
    uint32_t kind_ref_bytes;
    uint32_t system_bytes;
    uint32_t out_bytes;
    uint32_t view_bytes;
    const ev_system *system;
} evgraft_export;

__attribute__((warn_unused_result)) static inline bool evgraft_export_decl_sizes_ok(const evgraft_export *exported) {
    return exported->head_bytes == EVGRAFT_HEAD_BYTES && exported->entry_bytes == EVGRAFT_ENTRY_BYTES &&
           exported->field_bytes == EVGRAFT_FIELD_BYTES && exported->catalog_bytes == EVGRAFT_CATALOG_BYTES &&
           exported->handler_bytes == EVGRAFT_HANDLER_BYTES && exported->emit_bytes == EVGRAFT_EMIT_BYTES &&
           exported->fold_bytes == EVGRAFT_FOLD_BYTES && exported->read_bytes == EVGRAFT_READ_BYTES;
}

__attribute__((warn_unused_result)) static inline bool evgraft_export_wire_sizes_ok(const evgraft_export *exported) {
    return exported->selector_bytes == EVGRAFT_SELECTOR_BYTES && exported->module_bytes == EVGRAFT_MODULE_BYTES &&
           exported->bind_bytes == EVGRAFT_BIND_BYTES && exported->instance_bytes == EVGRAFT_INSTANCE_BYTES &&
           exported->subsystem_bytes == EVGRAFT_SUBSYSTEM_BYTES &&
           exported->kind_ref_bytes == EVGRAFT_KIND_REF_BYTES && exported->system_bytes == EVGRAFT_SYSTEM_BYTES;
}

__attribute__((warn_unused_result)) static inline bool evgraft_export_call_sizes_ok(const evgraft_export *exported) {
    return exported->out_bytes == EVGRAFT_OUT_BYTES && exported->view_bytes == EVGRAFT_VIEW_BYTES;
}

__attribute__((warn_unused_result)) static inline bool evgraft_export_sizes_ok(const evgraft_export *exported) {
    return evgraft_export_decl_sizes_ok(exported) && evgraft_export_wire_sizes_ok(exported) && evgraft_export_call_sizes_ok(exported);
}

__attribute__((warn_unused_result)) static inline bool evgraft_export_ok(const evgraft_export *exported) {
    if (exported == NULL || exported->system == NULL) return false;
    if (exported->contract != EVGRAFT_CONTRACT) return false;
    return evgraft_export_sizes_ok(exported);
}

_Static_assert(EVGRAFT_HEAD_BYTES == EV_HEAD_BYTES, "ev_head size matches EV_HEAD_BYTES");

#endif
