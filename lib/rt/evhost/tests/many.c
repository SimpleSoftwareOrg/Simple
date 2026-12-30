#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/tests/many.h"
#include "lib/sim/testfit/testfit.h"

enum {
    MANY_HALLS = 3,
    MANY_HALF = MANY_NOTES / 2,
    MANY_NAME_BYTES = 16,
    MANY_STEP_BYTES = 4096,
    MANY_INBOX_BYTES = 2048,
    MANY_INBOX_INPUTS = 16
};

static const ev_field many_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(many_note, value), .count = 1},
};

static const ev_entry hall_mark_entry = {.name = "hall.mark", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(many_note), .fields = many_fields, .field_count = 1};
static const ev_entry *const hall_mark_entries[] = {&hall_mark_entry};

static char many_names[MANY_NOTES][MANY_NAME_BYTES];
static ev_entry many_entries[MANY_NOTES];
static const ev_entry *many_listed[MANY_NOTES];
static ev_kind_ref many_inputs[MANY_NOTES];
static ev_fold many_folds[MANY_NOTES];
static ev_route many_routes[MANY_ROUTES];
static many_tally many_tallies[MANY_HALLS];

static const ev_catalog gate_catalog = {.name = "gate.door", .scope = 1, .entries = many_listed, .entry_count = MANY_NOTES};
static const ev_catalog hall_catalogs[MANY_HALLS] = {
    {.name = "left.hall", .scope = 1, .entries = hall_mark_entries, .entry_count = 1},
    {.name = "middle.hall", .scope = 1, .entries = hall_mark_entries, .entry_count = 1},
    {.name = "right.hall", .scope = 1, .entries = hall_mark_entries, .entry_count = 1},
};
static const ev_catalog hall_foreign[MANY_HALLS] = {
    {.name = "left.foreign", .scope = EV_SCOPE_FOREIGN, .entries = many_listed, .entry_count = MANY_NOTES},
    {.name = "middle.foreign", .scope = EV_SCOPE_FOREIGN, .entries = many_listed, .entry_count = MANY_NOTES},
    {.name = "right.foreign", .scope = EV_SCOPE_FOREIGN, .entries = many_listed, .entry_count = MANY_NOTES},
};

static void many_fold_note(void *state, const ev_head *head, const unsigned char *payload) {
    uint32_t *taken = state;
    uint32_t note = (uint32_t)head->kind - MANY_HALL_NOTE;
    (void)payload;
    if (note < MANY_NOTES) taken[note % MANY_HALF]++;
}

static const ev_selector full_selectors[] = {
    {.name = "hall.first", .offset = 0, .bytes = MANY_HALF * sizeof(uint32_t), .folds = many_folds, .fold_count = MANY_HALF},
    {.name = "hall.second", .offset = MANY_HALF * sizeof(uint32_t), .bytes = MANY_HALF * sizeof(uint32_t),
     .folds = &many_folds[MANY_HALF], .fold_count = MANY_HALF},
};
static const ev_selector few_selectors[] = {
    {.name = "hall.first", .offset = 0, .bytes = MANY_HALF * sizeof(uint32_t), .folds = many_folds,
     .fold_count = MANY_RIGHT_NOTES_BEFORE},
};
static const ev_module full_module = {.name = "hall.keeper", .selectors = full_selectors, .selector_count = 2,
                                      .state_bytes = sizeof(many_tally)};
static const ev_module few_module = {.name = "hall.keeper", .selectors = few_selectors, .selector_count = 1,
                                     .state_bytes = sizeof(many_tally)};

static const ev_instance hall_instances[MANY_HALLS] = {
    {.module = &full_module, .state = &many_tallies[0], .state_bytes = sizeof(many_tally)},
    {.module = &full_module, .state = &many_tallies[1], .state_bytes = sizeof(many_tally)},
    {.module = &full_module, .state = &many_tallies[2], .state_bytes = sizeof(many_tally)},
};
static const ev_instance few_instance = {.module = &few_module, .state = &many_tallies[2],
                                         .state_bytes = sizeof(many_tally)};

static const ev_subsystem gate_subsystem = {.name = "door", .catalog = &gate_catalog};
static const ev_subsystem hall_subsystems[MANY_HALLS] = {
    {.name = "hall", .catalog = &hall_catalogs[0], .instances = &hall_instances[0], .instance_count = 1},
    {.name = "hall", .catalog = &hall_catalogs[1], .instances = &hall_instances[1], .instance_count = 1},
    {.name = "hall", .catalog = &hall_catalogs[2], .instances = &hall_instances[2], .instance_count = 1},
};
static const ev_subsystem few_subsystem = {.name = "hall", .catalog = &hall_catalogs[2], .instances = &few_instance,
                                           .instance_count = 1};

static const ev_system gate_system = {.name = "gate", .subsystems = &gate_subsystem, .subsystem_count = 1,
                                      .inputs = many_inputs, .input_count = MANY_NOTES, .step_bytes = MANY_STEP_BYTES,
                                      .inbox_bytes = MANY_INBOX_BYTES, .inbox_inputs = MANY_INBOX_INPUTS};
static const ev_system left_system = {.name = "left", .subsystems = &hall_subsystems[0], .subsystem_count = 1,
                                      .foreign = &hall_foreign[0], .step_bytes = MANY_STEP_BYTES};
static const ev_system middle_system = {.name = "middle", .subsystems = &hall_subsystems[1], .subsystem_count = 1,
                                        .foreign = &hall_foreign[1], .step_bytes = MANY_STEP_BYTES};
static const ev_system right_system = {.name = "right", .subsystems = &hall_subsystems[2], .subsystem_count = 1,
                                       .foreign = &hall_foreign[2], .step_bytes = MANY_STEP_BYTES};
static const ev_system right_before_system = {.name = "right", .subsystems = &few_subsystem, .subsystem_count = 1,
                                              .foreign = &hall_foreign[2], .step_bytes = MANY_STEP_BYTES};

static const ev_system *const many_systems[] = {&gate_system, &left_system, &middle_system, &right_system};
static const ev_system *const before_systems[] = {&gate_system, &left_system, &middle_system, &right_before_system};

static const ev_application many_built = {.name = "many", .systems = many_systems, .system_count = MANY_SYSTEMS,
                                          .routes = many_routes, .route_count = MANY_ROUTES};
static const ev_application before_built = {.name = "many", .systems = before_systems, .system_count = MANY_SYSTEMS,
                                            .routes = many_routes, .route_count = MANY_ROUTES_BEFORE};

static void fill_note(uint16_t note) {
    static const char stem[] = "door.note_";
    static const char letters[] = "abcdefghij";
    static const char digits[] = "0123456789";
    char *name = many_names[note];
    memcpy(name, stem, sizeof stem - 1u);
    name[sizeof stem - 1u] = letters[note / 10u];
    name[sizeof stem] = digits[note % 10u];
    many_entries[note] = (ev_entry){.name = name, .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(many_note), .fields = many_fields, .field_count = 1};
    many_listed[note] = &many_entries[note];
    many_inputs[note] = (ev_kind_ref){.kind = testfit_u16(MANY_GATE_NOTE + note), .entry = &many_entries[note]};
    many_folds[note] = (ev_fold){.kind = testfit_u16(MANY_HALL_NOTE + note), .least = sizeof(many_note),
                                 .entry = &many_entries[note], .fold = many_fold_note};
}

static void fill_route(uint16_t row) {
    uint16_t note = row % MANY_NOTES;
    many_routes[row] = (ev_route){.from = MANY_GATE, .from_kind = (MANY_GATE_NOTE + note) & UINT16_MAX,
                                  .into = (MANY_LEFT + row / MANY_NOTES) & UINT16_MAX,
                                  .into_kind = (MANY_HALL_NOTE + note) & UINT16_MAX, .entry = &many_entries[note],
                                  .backfill = row >= MANY_ROUTES_BEFORE};
}

static void fill_all(void) {
    for (uint16_t note = 0; note < MANY_NOTES; note++) fill_note(note);
    for (uint16_t row = 0; row < MANY_ROUTES; row++) fill_route(row);
}

const ev_application *many_routes_before_application(void) {
    fill_all();
    return &before_built;
}

const ev_application *many_routes_application(void) {
    fill_all();
    return &many_built;
}

const many_tally *many_routes_tally(uint16_t system) {
    return system >= MANY_LEFT && system < MANY_SYSTEMS ? &many_tallies[system - MANY_LEFT] : NULL;
}

void many_routes_reset(void) {
    memset(many_tallies, 0, sizeof many_tallies);
}
