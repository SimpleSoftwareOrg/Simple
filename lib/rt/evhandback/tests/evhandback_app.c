#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhandback/tests/evhandback_app.h"

uint32_t evhandback_app_emit_notes;
uint32_t evhandback_app_emit_notes_two;

static evhandback_desk_state g_old_state;
static evhandback_desk_state g_new_state;

static const ev_field value_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(evhandback_ask, value), .count = 1},
};

static const ev_entry ask_entry = {
    .name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(evhandback_ask), .fields = value_fields, .field_count = 1,
};

static const ev_entry ack_entry = {
    .name = "desk.ack", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
    .fixed_bytes = sizeof(evhandback_note), .fields = value_fields, .field_count = 1,
};

static const ev_entry note_entry = {
    .name = "notes.one", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
    .fixed_bytes = sizeof(evhandback_note), .fields = value_fields, .field_count = 1,
};

static const ev_entry note_two_entry = {
    .name = "notes.two", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
    .fixed_bytes = sizeof(evhandback_note), .fields = value_fields, .field_count = 1,
};

static void emit_value(ev_out *out, uint16_t kind, uint64_t value) {
    evhandback_note note = {.value = value};
    unsigned char *place = ev_reserve(out, kind, sizeof note);
    if (place == NULL) return;
    memcpy(place, &note, sizeof note);
    ev_commit(out);
}

static void on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    evhandback_ask ask;
    (void)view;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    emit_value(out, HB_ACK_KIND, ask.value);
}

static void on_started_notes(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    for (uint32_t index = 0; index < evhandback_app_emit_notes; index++) emit_value(out, HB_NOTE_KIND, index + 1u);
    for (uint32_t index = 0; index < evhandback_app_emit_notes_two; index++) {
        emit_value(out, HB_NOTE_KIND_TWO, index + 1u);
    }
}

static void fold_desk(void *state, const ev_head *head, const unsigned char *payload) {
    evhandback_desk_state *desk = state;
    evhandback_ask ask;
    if (head->kind == HB_ASK_KIND) {
        memcpy(&ask, payload, sizeof ask);
        desk->last_value = ask.value;
        desk->asks++;
        return;
    }
    if (head->kind == EV_KIND_STARTED) desk->starts++;
    if (head->kind == EV_KIND_STEP_REFUSED) desk->refusals++;
}

static const ev_emit ask_emits[] = {
    {.kind = HB_ACK_KIND, .most = 1, .entry = &ack_entry},
};

static const ev_handler desk_handlers[] = {
    {.kind = HB_ASK_KIND, .least = sizeof(evhandback_ask), .entry = &ask_entry,
     .handle = on_ask, .emits = ask_emits, .emit_count = 1},
};

static const ev_fold desk_folds[] = {
    {.kind = HB_ASK_KIND, .least = sizeof(evhandback_ask), .entry = &ask_entry, .fold = fold_desk},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = fold_desk},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = fold_desk},
};

static const ev_selector desk_selectors[] = {
    {.name = "desk.state", .offset = 0, .bytes = sizeof(evhandback_desk_state),
     .folds = desk_folds, .fold_count = 3},
};

static const ev_module desk_module = {
    .name = "desk.core", .handlers = desk_handlers, .handler_count = 1,
    .selectors = desk_selectors, .selector_count = 1, .state_bytes = sizeof(evhandback_desk_state),
};

static const ev_entry *const desk_entries[] = {&ask_entry, &ack_entry};
static const ev_catalog desk_catalog = {
    .name = "front.desk", .scope = 1, .entries = desk_entries, .entry_count = 2,
};

static const ev_emit note_emits[] = {
    {.kind = HB_NOTE_KIND, .most = HB_MAX_EMIT_NOTES, .entry = &note_entry},
    {.kind = HB_NOTE_KIND_TWO, .most = HB_MAX_EMIT_NOTES, .entry = &note_two_entry},
};

static const ev_handler note_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = on_started_notes, .emits = note_emits, .emit_count = 2},
};

static const ev_module note_module = {
    .name = "notes.core", .handlers = note_handlers, .handler_count = 1,
};

static const ev_instance note_instances[] = {{.module = &note_module}};
static const ev_entry *const note_entries[] = {&note_entry, &note_two_entry};
static const ev_catalog note_catalog = {
    .name = "front.notes", .scope = 2, .entries = note_entries, .entry_count = 2,
};

static const ev_instance old_instances[] = {
    {.module = &desk_module, .state = &g_old_state, .state_bytes = sizeof g_old_state},
};
static const ev_instance new_instances[] = {
    {.module = &desk_module, .state = &g_new_state, .state_bytes = sizeof g_new_state},
};

static const ev_subsystem old_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = old_instances, .instance_count = 1},
};
static const ev_subsystem new_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = new_instances, .instance_count = 1},
    {.name = "notes", .catalog = &note_catalog, .instances = note_instances, .instance_count = 1},
};

static const ev_kind_ref desk_inputs[] = {
    {.kind = HB_ASK_KIND, .entry = &ask_entry},
};

static const ev_system old_system = {
    .name = "front", .subsystems = old_subsystems, .subsystem_count = 1,
    .inputs = desk_inputs, .input_count = 1, .step_bytes = HB_STEP_BYTES,
    .inbox_bytes = HB_INBOX_BYTES, .inbox_inputs = HB_INBOX_INPUTS,
};
static const ev_system new_system = {
    .name = "front", .subsystems = new_subsystems, .subsystem_count = 2,
    .inputs = desk_inputs, .input_count = 1, .step_bytes = HB_STEP_BYTES,
    .inbox_bytes = HB_INBOX_BYTES, .inbox_inputs = HB_INBOX_INPUTS,
};

static const ev_system *const old_systems[] = {&old_system};
static const ev_system *const new_systems[] = {&new_system};

static const ev_application old_application = {
    .name = "handback", .systems = old_systems, .system_count = 1,
};
static const ev_application new_application = {
    .name = "handback", .systems = new_systems, .system_count = 1,
};

const ev_application *evhandback_app_old(void) {
    return &old_application;
}

const ev_application *evhandback_app_new(void) {
    return &new_application;
}

evhandback_desk_state *evhandback_app_old_state(void) {
    return &g_old_state;
}

evhandback_desk_state *evhandback_app_new_state(void) {
    return &g_new_state;
}

void evhandback_app_reset(void) {
    evhandback_app_emit_notes = 0;
    evhandback_app_emit_notes_two = 0;
    memset(&g_old_state, 0, sizeof g_old_state);
    memset(&g_new_state, 0, sizeof g_new_state);
}
