#include <string.h>

#include "lib/drv/framecheck/tests/kit.h"

static kit_panel_state kit_panel_mem;

static void kit_forward_wanted(ev_out *out, const unsigned char *payload, uint32_t len) {
    void *dest = ev_reserve(out, KIT_OUT_WANTED, len);
    if (dest == NULL) {
        return;
    }
    memcpy(dest, payload, len);
    ev_commit(out);
}

static void kit_on_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                          ev_out *out) {
    (void)view;
    if (head->kind == KIT_ASK_WANTED) {
        kit_forward_wanted(out, payload, head->len);
    }
}

static void kit_on_other(const ev_view *view, const ev_head *head, const unsigned char *payload,
                         ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static void kit_fold_done(void *state_ptr, const ev_head *head, const unsigned char *payload) {
    kit_panel_state *state = state_ptr;
    uint32_t slot = state->count < KIT_LOG_CAP ? state->count : KIT_LOG_CAP - 1u;
    kit_seen_event *seen = &state->events[slot];
    memset(seen, 0, sizeof *seen);
    seen->kind = head->kind;
    seen->len = head->len <= FRAMECHECK_DONE_BYTES ? head->len : FRAMECHECK_DONE_BYTES;
    if (seen->len > 0u) {
        memcpy(seen->payload, payload, seen->len);
    }
    if (state->count < KIT_LOG_CAP) {
        state->count++;
    }
    state->total++;
}

static const ev_field kit_ask_wanted_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(framecheck_wanted, request_num), .count = 1},
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(framecheck_wanted, frame_hash), .count = 32},
    {.name = "ref_hash", .scalar = EV_U8, .offset = offsetof(framecheck_wanted, ref_hash), .count = 32},
    {.name = "left", .scalar = EV_U16, .offset = offsetof(framecheck_wanted, left), .count = 1},
    {.name = "top", .scalar = EV_U16, .offset = offsetof(framecheck_wanted, top), .count = 1},
    {.name = "width", .scalar = EV_U16, .offset = offsetof(framecheck_wanted, width), .count = 1},
    {.name = "height", .scalar = EV_U16, .offset = offsetof(framecheck_wanted, height), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(framecheck_wanted, kind), .count = 1},
    {.name = "tol_pct", .scalar = EV_U8, .offset = offsetof(framecheck_wanted, tol_pct), .count = 1},
    {.name = "delta", .scalar = EV_U8, .offset = offsetof(framecheck_wanted, delta), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(framecheck_wanted, reserved), .count = 5},
};

static const ev_entry kit_ask_wanted_entry = {
    .name = "panel.ask_wanted", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(framecheck_wanted), .fields = kit_ask_wanted_fields, .field_count = 11,
};

static const ev_emit kit_emits_wanted[] = {{.kind = KIT_OUT_WANTED, .most = 1, .entry = &framecheck_wanted_entry}};

static const ev_handler kit_handlers[] = {
    {KIT_ASK_WANTED, sizeof(framecheck_wanted), &kit_ask_wanted_entry, kit_on_wanted, kit_emits_wanted, 1},
    {KIT_IN_DONE, sizeof(framecheck_done), &framecheck_done_entry, kit_on_other, NULL, 0},
    {KIT_IN_BLOB_STORED, sizeof(io_blob_stored), &io_blob_stored_entry, kit_on_other, NULL, 0},
};

static const ev_fold kit_folds[] = {
    {KIT_IN_DONE, sizeof(framecheck_done), &framecheck_done_entry, kit_fold_done},
};

static const ev_selector kit_selectors[] = {
    {.name = "panel.log", .offset = 0, .bytes = sizeof(kit_panel_state), .folds = kit_folds, .fold_count = 1},
};

static const ev_module kit_module = {
    .name = "panel.mod",
    .handlers = kit_handlers,
    .handler_count = 3,
    .selectors = kit_selectors,
    .selector_count = 1,
    .state_bytes = sizeof(kit_panel_state),
};

static const ev_entry *const kit_entries[] = {
    &kit_ask_wanted_entry,
    &framecheck_wanted_entry,
    &framecheck_done_entry,
    &io_blob_stored_entry,
};

static const ev_catalog *const kit_libraries[] = {&framecheck_library, &io_library};

static const ev_catalog kit_catalog = {
    .name = "host.panel",
    .scope = 1,
    .entries = kit_entries,
    .entry_count = 4,
    .libraries = kit_libraries,
    .library_count = 2,
};

static const ev_instance kit_instances[] = {
    {.module = &kit_module, .state = &kit_panel_mem, .state_bytes = sizeof kit_panel_mem},
};

static const ev_subsystem kit_subsystems[] = {
    {.name = "panel", .catalog = &kit_catalog, .instances = kit_instances, .instance_count = 1},
};

static const ev_kind_ref kit_inputs[] = {
    {KIT_ASK_WANTED, &kit_ask_wanted_entry},
    {KIT_IN_DONE, &framecheck_done_entry},
    {KIT_IN_BLOB_STORED, &io_blob_stored_entry},
};

static const ev_kind_ref kit_outlets[] = {
    {KIT_OUT_WANTED, &framecheck_wanted_entry},
};

static const ev_system kit_system = {
    .name = "host",
    .subsystems = kit_subsystems,
    .subsystem_count = 1,
    .inputs = kit_inputs,
    .input_count = 3,
    .outlets = kit_outlets,
    .outlet_count = 1,
    .step_bytes = 512,
    .inbox_bytes = 4096,
    .inbox_inputs = 32,
};

static const ev_system *const kit_systems[] = {&kit_system};

const ev_application kit_app = {
    .name = "panelapp",
    .systems = kit_systems,
    .system_count = 1,
};

const kit_panel_state *framecheck_kit_state(void) {
    return &kit_panel_mem;
}

void framecheck_kit_clear_panel(void) {
    memset(&kit_panel_mem, 0, sizeof kit_panel_mem);
}
