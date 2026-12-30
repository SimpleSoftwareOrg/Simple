#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/tests/unread.h"

enum { NAME_ROOM = 16, NAME_LETTER_AT = 10 };

uint32_t evhost_unread_wanted[UNREAD_KINDS];

static const ev_field note_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(pair_note, value), .count = 1},
};

static char note_names[UNREAD_KINDS][NAME_ROOM];
static ev_entry note_entries[UNREAD_KINDS];
static const ev_entry *note_list[UNREAD_KINDS];
static ev_emit note_emits[UNREAD_KINDS];
static ev_kind_ref annex_outlets[UNREAD_ANNEX_OUTLETS];

static const ev_catalog note_catalog = {.name = "front.notes", .scope = 2, .entries = note_list,
                                        .entry_count = UNREAD_KINDS};

static void write_note(ev_out *out, uint32_t index) {
    pair_note note = {.value = index};
    unsigned char *bytes = ev_reserve(out, note_emits[index].kind, sizeof note);
    if (bytes == NULL) return;
    memcpy(bytes, &note, sizeof note);
    ev_commit(out);
}

static void noter_on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    for (uint32_t index = 0; index < UNREAD_KINDS; index++) {
        for (uint32_t written = 0; written < evhost_unread_wanted[index]; written++) write_note(out, index);
    }
}

static const ev_handler noter_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = noter_on_started, .emits = note_emits, .emit_count = UNREAD_KINDS},
};

static const ev_module noter_module = {.name = "notes.noter", .handlers = noter_handlers, .handler_count = 1};
static const ev_instance noter_instances[] = {{.module = &noter_module}};
static const ev_subsystem notes_subsystem = {.name = "notes", .catalog = &note_catalog,
                                             .instances = noter_instances, .instance_count = 1};

static ev_subsystem front_list[2];
static ev_system front_grown;
static const ev_system annex_system = {.name = "annex", .subsystems = &notes_subsystem, .subsystem_count = 1,
                                       .outlets = annex_outlets, .outlet_count = UNREAD_ANNEX_OUTLETS,
                                       .step_bytes = ROOMY_STEP_BYTES};
static const ev_system attic_system = {.name = "attic", .subsystems = &notes_subsystem, .subsystem_count = 1,
                                       .step_bytes = ROOMY_STEP_BYTES};
static const ev_system *newer_systems[2];
static const ev_system *wider_systems[4];
static ev_application newer_application;
static ev_application wider_application;

static void fill_notes(void) {
    uint16_t kind = UNREAD_NOTE;
    for (uint16_t index = 0; index < UNREAD_KINDS; index++) {
        memcpy(note_names[index], "notes.kinda", NAME_LETTER_AT + 1u);
        note_names[index][NAME_LETTER_AT] = "abcdefghijklmnopqrst"[index];
        note_entries[index] = (ev_entry){.name = note_names[index], .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                         .fixed_bytes = sizeof(pair_note), .fields = note_fields, .field_count = 1};
        note_list[index] = &note_entries[index];
        note_emits[index] = (ev_emit){.kind = kind, .most = UNREAD_MOST, .entry = &note_entries[index]};
        kind++;
    }
    for (uint16_t index = 0; index < UNREAD_ANNEX_OUTLETS; index++) {
        annex_outlets[index] = (ev_kind_ref){.kind = note_emits[index].kind, .entry = &note_entries[index]};
    }
}

const ev_application *evhost_unread_newer(void) {
    const ev_system *const *pair = pair_application.systems;
    fill_notes();
    front_list[0] = pair[FRONT]->subsystems[0];
    front_list[1] = notes_subsystem;
    front_grown = *pair[FRONT];
    front_grown.subsystems = front_list;
    front_grown.subsystem_count = 2;
    front_grown.step_bytes = ROOMY_STEP_BYTES;
    newer_systems[FRONT] = &front_grown;
    newer_systems[BACK] = pair[BACK];
    newer_application = pair_application;
    newer_application.systems = newer_systems;
    return &newer_application;
}

const ev_application *evhost_unread_wider(void) {
    fill_notes();
    wider_systems[FRONT] = pair_application.systems[FRONT];
    wider_systems[BACK] = pair_application.systems[BACK];
    wider_systems[UNREAD_ANNEX] = &annex_system;
    wider_systems[UNREAD_ATTIC] = &attic_system;
    wider_application = pair_application;
    wider_application.systems = wider_systems;
    wider_application.system_count = 4;
    return &wider_application;
}
