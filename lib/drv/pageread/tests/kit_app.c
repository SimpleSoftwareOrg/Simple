#include <string.h>

#include "lib/drv/pageread/tests/kit.h"

static kit_panel_state kit_panel_mem;

static void kit_forward(ev_out *out, uint16_t kind, const unsigned char *payload, uint32_t len) {
    void *dest = ev_reserve(out, kind, len);
    if (dest == NULL) {
        return;
    }
    memcpy(dest, payload, len);
    ev_commit(out);
}

static void kit_on_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                          ev_out *out) {
    (void)view;
    if (head->len >= sizeof(kit_ask_head)) {
        kit_forward(out, KIT_OUT_WANTED, payload + sizeof(kit_ask_head), head->len - KIT_HEAD_BYTES);
    }
}

static void kit_on_cancel(const ev_view *view, const ev_head *head, const unsigned char *payload,
                          ev_out *out) {
    (void)view;
    kit_forward(out, KIT_OUT_CANCEL, payload, head->len);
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
    if (head->len == sizeof(pageread_done) && state->count < KIT_DONE_CAP) {
        memcpy(&state->done[state->count], payload, sizeof(pageread_done));
        state->count++;
    }
}

static const ev_field kit_ask_fields[] = {
    {.name = "len", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(kit_ask_head, len), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(kit_ask_head, reserved),
     .count = 1},
};

static const ev_entry kit_ask_entry = {
    .name = "panel.ask_wanted", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(kit_ask_head),
    .fields = kit_ask_fields, .field_count = 2, .tail = EV_TAIL_TEXT, .tail_max_bytes = PAGEREAD_WANTED_MOST,
};

static const ev_field kit_cancel_fields[] = {
    {.name = "cancel_num", .scalar = EV_U64, .offset = offsetof(pageread_cancel, cancel_num), .count = 1},
};

static const ev_entry kit_ask_cancel_entry = {
    .name = "panel.ask_cancel", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(pageread_cancel),
    .fields = kit_cancel_fields, .field_count = 1,
};

static const ev_emit kit_emits_wanted[] = {{.kind = KIT_OUT_WANTED, .most = 1, .entry = &pageread_wanted_entry}};
static const ev_emit kit_emits_cancel[] = {{.kind = KIT_OUT_CANCEL, .most = 1, .entry = &pageread_cancel_entry}};

static const ev_handler kit_handlers[] = {
    {KIT_ASK_WANTED, sizeof(kit_ask_head), &kit_ask_entry, kit_on_wanted, kit_emits_wanted, 1},
    {KIT_ASK_CANCEL, sizeof(pageread_cancel), &kit_ask_cancel_entry, kit_on_cancel, kit_emits_cancel, 1},
    {KIT_IN_DONE, sizeof(pageread_done), &pageread_done_entry, kit_on_other, NULL, 0},
    {KIT_IN_BLOB_STORED, sizeof(io_blob_stored), &io_blob_stored_entry, kit_on_other, NULL, 0},
};

static const ev_fold kit_folds[] = {
    {KIT_IN_DONE, sizeof(pageread_done), &pageread_done_entry, kit_fold_done},
};

static const ev_selector kit_selectors[] = {
    {.name = "panel.log", .offset = 0, .bytes = sizeof(kit_panel_state), .folds = kit_folds, .fold_count = 1},
};

static const ev_module kit_module = {
    .name = "panel.mod",
    .handlers = kit_handlers,
    .handler_count = 4,
    .selectors = kit_selectors,
    .selector_count = 1,
    .state_bytes = sizeof(kit_panel_state),
};

static const ev_entry *const kit_entries[] = {
    &kit_ask_entry,
    &kit_ask_cancel_entry,
    &pageread_wanted_entry,
    &pageread_cancel_entry,
    &pageread_done_entry,
    &io_blob_stored_entry,
};

static const ev_catalog *const kit_libraries[] = {&pageread_library, &io_library};

static const ev_catalog kit_catalog = {
    .name = "host.panel",
    .scope = 1,
    .entries = kit_entries,
    .entry_count = 6,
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
    {KIT_ASK_WANTED, &kit_ask_entry},
    {KIT_ASK_CANCEL, &kit_ask_cancel_entry},
    {KIT_IN_DONE, &pageread_done_entry},
    {KIT_IN_BLOB_STORED, &io_blob_stored_entry},
};

static const ev_kind_ref kit_outlets[] = {
    {KIT_OUT_WANTED, &pageread_wanted_entry},
    {KIT_OUT_CANCEL, &pageread_cancel_entry},
};

static const ev_system kit_system = {
    .name = "host",
    .subsystems = kit_subsystems,
    .subsystem_count = 1,
    .inputs = kit_inputs,
    .input_count = 4,
    .outlets = kit_outlets,
    .outlet_count = 2,
    .step_bytes = 32768,
    .inbox_bytes = 131072,
    .inbox_inputs = 16,
};

static const ev_system *const kit_systems[] = {&kit_system};

const ev_application kit_app = {
    .name = "panelapp",
    .systems = kit_systems,
    .system_count = 1,
};

const kit_panel_state *pageread_kit_state(void) {
    return &kit_panel_mem;
}

void pageread_kit_clear_panel(void) {
    memset(&kit_panel_mem, 0, sizeof kit_panel_mem);
}
