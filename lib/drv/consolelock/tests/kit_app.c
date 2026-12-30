#include <string.h>

#include "lib/drv/consolelock/tests/kit.h"

static void cl_kit_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    void *dest;
    (void)view;
    if (head->kind != CL_KIT_ASK_PROBE) {
        return;
    }
    dest = ev_reserve(out, CL_KIT_OUT_PROBE, head->len);
    if (dest == NULL) {
        return;
    }
    memcpy(dest, payload, head->len);
    ev_commit(out);
}

static void cl_kit_on_result(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static void cl_kit_fold_result(void *state_ptr, const ev_head *head, const unsigned char *payload) {
    cl_kit_state *state = state_ptr;
    uint32_t slot = state->count < CL_KIT_LOG_CAP ? state->count : CL_KIT_LOG_CAP - 1u;
    cl_kit_seen *seen = &state->events[slot];
    memset(seen, 0, sizeof *seen);
    seen->kind = head->kind;
    seen->len = head->len <= CONSOLELOCK_LOCKED_BYTES ? head->len : CONSOLELOCK_LOCKED_BYTES;
    if (seen->len > 0u) {
        memcpy(seen->payload, payload, seen->len);
    }
    if (state->count < CL_KIT_LOG_CAP) {
        state->count++;
    }
    state->total++;
}

static const ev_field cl_ask_probe_fields[] = {
    {.name = "probe_num", .scalar = EV_U64, .offset = offsetof(consolelock_probe, probe_num), .count = 1},
};

static const ev_entry cl_ask_probe_entry = {
    .name = "lockwatch.ask_probe", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(consolelock_probe), .fields = cl_ask_probe_fields, .field_count = 1};

static const ev_emit cl_kit_emits[] = {{.kind = CL_KIT_OUT_PROBE, .most = 1, .entry = &consolelock_probe_entry}};

static const ev_handler cl_kit_handlers[] = {
    {CL_KIT_ASK_PROBE, sizeof(consolelock_probe), &cl_ask_probe_entry, cl_kit_on_ask, cl_kit_emits, 1},
    {CL_KIT_IN_LOCKED, sizeof(consolelock_locked), &consolelock_locked_entry, cl_kit_on_result, NULL, 0},
    {CL_KIT_IN_UNLOCKED, sizeof(consolelock_unlocked), &consolelock_unlocked_entry, cl_kit_on_result, NULL, 0},
};

static const ev_fold cl_kit_folds[] = {
    {CL_KIT_IN_LOCKED, sizeof(consolelock_locked), &consolelock_locked_entry, cl_kit_fold_result},
    {CL_KIT_IN_UNLOCKED, sizeof(consolelock_unlocked), &consolelock_unlocked_entry, cl_kit_fold_result},
};

static const ev_selector cl_kit_selectors[] = {
    {.name = "lockwatch.log", .offset = 0, .bytes = sizeof(cl_kit_state), .folds = cl_kit_folds, .fold_count = 2},
};

static const ev_module cl_kit_module = {
    .name = "lockwatch.mod",
    .handlers = cl_kit_handlers,
    .handler_count = 3,
    .selectors = cl_kit_selectors,
    .selector_count = 1,
    .state_bytes = sizeof(cl_kit_state),
};

static const ev_entry *const cl_kit_entries[] = {
    &cl_ask_probe_entry,
    &consolelock_probe_entry,
    &consolelock_locked_entry,
    &consolelock_unlocked_entry,
};

static const ev_catalog *const cl_kit_libraries[] = {&consolelock_library};

static const ev_catalog cl_kit_catalog = {
    .name = "watch.lockwatch",
    .scope = 1,
    .entries = cl_kit_entries,
    .entry_count = 4,
    .libraries = cl_kit_libraries,
    .library_count = 1,
};

static cl_kit_state cl_kit_mem;

static const ev_instance cl_kit_instances[] = {
    {.module = &cl_kit_module, .state = &cl_kit_mem, .state_bytes = sizeof cl_kit_mem},
};

static const ev_subsystem cl_kit_subsystems[] = {
    {.name = "lockwatch", .catalog = &cl_kit_catalog, .instances = cl_kit_instances, .instance_count = 1},
};

static const ev_kind_ref cl_kit_inputs[] = {
    {CL_KIT_ASK_PROBE, &cl_ask_probe_entry},
    {CL_KIT_IN_LOCKED, &consolelock_locked_entry},
    {CL_KIT_IN_UNLOCKED, &consolelock_unlocked_entry},
};

static const ev_kind_ref cl_kit_outlets[] = {
    {CL_KIT_OUT_PROBE, &consolelock_probe_entry},
};

static const ev_system cl_kit_system = {
    .name = "watch",
    .subsystems = cl_kit_subsystems,
    .subsystem_count = 1,
    .inputs = cl_kit_inputs,
    .input_count = 3,
    .outlets = cl_kit_outlets,
    .outlet_count = 1,
    .step_bytes = 256,
    .inbox_bytes = 4096,
    .inbox_inputs = 32,
};

static const ev_system *const cl_kit_systems[] = {&cl_kit_system};

const ev_application cl_kit_app = {
    .name = "watchapp",
    .systems = cl_kit_systems,
    .system_count = 1,
};

const cl_kit_state *consolelock_kit_state(void) {
    return &cl_kit_mem;
}

void consolelock_kit_clear_panel(void) {
    memset(&cl_kit_mem, 0, sizeof cl_kit_mem);
}
