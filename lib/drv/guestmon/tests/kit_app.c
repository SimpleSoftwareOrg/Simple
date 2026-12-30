#include <string.h>

#include "lib/drv/guestmon/tests/kit.h"

static void kit_forward(ev_out *out, uint16_t kind, const void *payload, uint32_t len) {
    void *dest = ev_reserve(out, kind, len);
    if (dest == NULL) {
        return;
    }
    memcpy(dest, payload, len);
    ev_commit(out);
}

static void kit_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    if (head->kind == KIT_ASK_MOVE) {
        kit_forward(out, KIT_OUT_MOVE, payload, head->len);
    } else if (head->kind == KIT_ASK_BUTTON) {
        kit_forward(out, KIT_OUT_BUTTON, payload, head->len);
    } else if (head->kind == KIT_ASK_KEY) {
        kit_forward(out, KIT_OUT_KEY, payload, head->len);
    } else if (head->kind == KIT_ASK_SHOT) {
        kit_forward(out, KIT_OUT_SHOT, payload, head->len);
    }
}

static void kit_on_result(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static void kit_fold_result(void *state_ptr, const ev_head *head, const unsigned char *payload) {
    kit_panel_state *state = state_ptr;
    uint32_t slot = state->count < KIT_LOG_CAP ? state->count : KIT_LOG_CAP - 1u;
    kit_seen_event *seen = &state->events[slot];
    memset(seen, 0, sizeof *seen);
    seen->kind = head->kind;
    seen->len = head->len <= GUESTMON_SHOT_DONE_BYTES ? head->len : GUESTMON_SHOT_DONE_BYTES;
    if (seen->len > 0u) {
        memcpy(seen->payload, payload, seen->len);
    }
    if (state->count < KIT_LOG_CAP) {
        state->count++;
    }
    state->total++;
}

static const ev_field kit_ask_move_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_pointer_move, request_num), .count = 1},
    {.name = "pos_x", .scalar = EV_U16, .offset = offsetof(guestmon_pointer_move, pos_x), .count = 1},
    {.name = "pos_y", .scalar = EV_U16, .offset = offsetof(guestmon_pointer_move, pos_y), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guestmon_pointer_move, reserved), .count = 4},
};

static const ev_field kit_ask_button_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_button, request_num), .count = 1},
    {.name = "button", .scalar = EV_U8, .offset = offsetof(guestmon_button, button), .count = 1},
    {.name = "pressed", .scalar = EV_U8, .offset = offsetof(guestmon_button, pressed), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guestmon_button, reserved), .count = 6},
};

static const ev_field kit_ask_key_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_key, request_num), .count = 1},
    {.name = "key_code", .scalar = EV_U16, .offset = offsetof(guestmon_key, key_code), .count = 1},
    {.name = "pressed", .scalar = EV_U8, .offset = offsetof(guestmon_key, pressed), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guestmon_key, reserved), .count = 5},
};

static const ev_field kit_ask_shot_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_screendump, request_num), .count = 1},
};

static const ev_entry kit_ask_move_entry = {
    .name = "panel.ask_move", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_pointer_move), .fields = kit_ask_move_fields, .field_count = 4};
static const ev_entry kit_ask_button_entry = {
    .name = "panel.ask_button", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_button), .fields = kit_ask_button_fields, .field_count = 4};
static const ev_entry kit_ask_key_entry = {
    .name = "panel.ask_key", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_key), .fields = kit_ask_key_fields, .field_count = 4};
static const ev_entry kit_ask_shot_entry = {
    .name = "panel.ask_shot", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_screendump), .fields = kit_ask_shot_fields, .field_count = 1};

static const ev_emit kit_emits_move[] = {{.kind = KIT_OUT_MOVE, .most = 1, .entry = &guestmon_pointer_move_entry}};
static const ev_emit kit_emits_button[] = {{.kind = KIT_OUT_BUTTON, .most = 1, .entry = &guestmon_button_entry}};
static const ev_emit kit_emits_key[] = {{.kind = KIT_OUT_KEY, .most = 1, .entry = &guestmon_key_entry}};
static const ev_emit kit_emits_shot[] = {{.kind = KIT_OUT_SHOT, .most = 1, .entry = &guestmon_screendump_entry}};

static const ev_handler kit_handlers[] = {
    {KIT_ASK_MOVE, sizeof(guestmon_pointer_move), &kit_ask_move_entry, kit_on_ask, kit_emits_move, 1},
    {KIT_ASK_BUTTON, sizeof(guestmon_button), &kit_ask_button_entry, kit_on_ask, kit_emits_button, 1},
    {KIT_ASK_KEY, sizeof(guestmon_key), &kit_ask_key_entry, kit_on_ask, kit_emits_key, 1},
    {KIT_ASK_SHOT, sizeof(guestmon_screendump), &kit_ask_shot_entry, kit_on_ask, kit_emits_shot, 1},
    {KIT_IN_DONE, sizeof(guestmon_done), &guestmon_done_entry, kit_on_result, NULL, 0},
    {KIT_IN_SHOT_DONE, sizeof(guestmon_shot_done), &guestmon_shot_done_entry, kit_on_result, NULL, 0},
    {KIT_IN_FAILED, sizeof(guestmon_failed), &guestmon_failed_entry, kit_on_result, NULL, 0},
    {KIT_IN_UP, sizeof(guestmon_up), &guestmon_up_entry, kit_on_result, NULL, 0},
    {KIT_IN_DOWN, sizeof(guestmon_down), &guestmon_down_entry, kit_on_result, NULL, 0},
    {KIT_IN_VM_EVENT, sizeof(guestmon_vm_event), &guestmon_vm_event_entry, kit_on_result, NULL, 0},
    {KIT_IN_BLOB_STORED, sizeof(io_blob_stored), &io_blob_stored_entry, kit_on_result, NULL, 0},
};

static const ev_fold kit_folds[] = {
    {KIT_IN_DONE, sizeof(guestmon_done), &guestmon_done_entry, kit_fold_result},
    {KIT_IN_SHOT_DONE, sizeof(guestmon_shot_done), &guestmon_shot_done_entry, kit_fold_result},
    {KIT_IN_FAILED, sizeof(guestmon_failed), &guestmon_failed_entry, kit_fold_result},
    {KIT_IN_UP, sizeof(guestmon_up), &guestmon_up_entry, kit_fold_result},
    {KIT_IN_DOWN, sizeof(guestmon_down), &guestmon_down_entry, kit_fold_result},
    {KIT_IN_VM_EVENT, sizeof(guestmon_vm_event), &guestmon_vm_event_entry, kit_fold_result},
    {KIT_IN_BLOB_STORED, sizeof(io_blob_stored), &io_blob_stored_entry, kit_fold_result},
};

static const ev_selector kit_selectors[] = {
    {.name = "panel.log", .offset = 0, .bytes = sizeof(kit_panel_state), .folds = kit_folds,
     .fold_count = sizeof kit_folds / sizeof kit_folds[0]},
};

static const ev_module kit_module = {
    .name = "panel.mod",
    .handlers = kit_handlers,
    .handler_count = sizeof kit_handlers / sizeof kit_handlers[0],
    .selectors = kit_selectors,
    .selector_count = 1,
    .state_bytes = sizeof(kit_panel_state),
};

static const ev_entry *const kit_entries[] = {
    &kit_ask_move_entry,
    &kit_ask_button_entry,
    &kit_ask_key_entry,
    &kit_ask_shot_entry,
    &guestmon_pointer_move_entry,
    &guestmon_button_entry,
    &guestmon_key_entry,
    &guestmon_screendump_entry,
    &guestmon_done_entry,
    &guestmon_shot_done_entry,
    &guestmon_failed_entry,
    &guestmon_up_entry,
    &guestmon_down_entry,
    &guestmon_vm_event_entry,
    &io_blob_stored_entry,
};

static const ev_catalog *const kit_libraries[] = {&guestmon_library, &io_library};

static const ev_catalog kit_catalog = {
    .name = "host.panel",
    .scope = 1,
    .entries = kit_entries,
    .entry_count = sizeof kit_entries / sizeof kit_entries[0],
    .libraries = kit_libraries,
    .library_count = 2,
};

static kit_panel_state kit_panel_mem;

static const ev_instance kit_instances[] = {
    {.module = &kit_module, .state = &kit_panel_mem, .state_bytes = sizeof kit_panel_mem},
};

static const ev_subsystem kit_subsystems[] = {
    {.name = "panel", .catalog = &kit_catalog, .instances = kit_instances, .instance_count = 1},
};

static const ev_kind_ref kit_inputs[] = {
    {KIT_ASK_MOVE, &kit_ask_move_entry},
    {KIT_ASK_BUTTON, &kit_ask_button_entry},
    {KIT_ASK_KEY, &kit_ask_key_entry},
    {KIT_ASK_SHOT, &kit_ask_shot_entry},
    {KIT_IN_DONE, &guestmon_done_entry},
    {KIT_IN_SHOT_DONE, &guestmon_shot_done_entry},
    {KIT_IN_FAILED, &guestmon_failed_entry},
    {KIT_IN_UP, &guestmon_up_entry},
    {KIT_IN_DOWN, &guestmon_down_entry},
    {KIT_IN_VM_EVENT, &guestmon_vm_event_entry},
    {KIT_IN_BLOB_STORED, &io_blob_stored_entry},
};

static const ev_kind_ref kit_outlets[] = {
    {KIT_OUT_MOVE, &guestmon_pointer_move_entry},
    {KIT_OUT_BUTTON, &guestmon_button_entry},
    {KIT_OUT_KEY, &guestmon_key_entry},
    {KIT_OUT_SHOT, &guestmon_screendump_entry},
};

static const ev_system kit_system = {
    .name = "host",
    .subsystems = kit_subsystems,
    .subsystem_count = 1,
    .inputs = kit_inputs,
    .input_count = sizeof kit_inputs / sizeof kit_inputs[0],
    .outlets = kit_outlets,
    .outlet_count = sizeof kit_outlets / sizeof kit_outlets[0],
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

const kit_panel_state *guestmon_kit_state(void) {
    return &kit_panel_mem;
}

void guestmon_kit_clear_panel(void) {
    memset(&kit_panel_mem, 0, sizeof kit_panel_mem);
}
