#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtake/tests/evtake_app.h"

static const ev_field ask_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(evtake_desk_ask, key), .count = 1},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(evtake_desk_ask, amount), .count = 1},
    {.name = "mode", .scalar = EV_U16, .offset = offsetof(evtake_desk_ask, mode), .count = 1, .bounded = true,
     .low = 0, .high = EVTAKE_ASK_MODE_MAX},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(evtake_desk_ask, note_bytes),
     .count = 1},
};

static const ev_field reply_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(evtake_desk_reply, key), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(evtake_desk_reply, total), .count = 1},
};

static const ev_field batch_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(evtake_desk_batch, key), .count = 1},
    {.name = "lines", .scalar = EV_U32, .offset = offsetof(evtake_desk_batch, lines), .count = 1, .bounded = true,
     .low = 0, .high = EVTAKE_BATCH_LINES},
    {.name = "replies", .scalar = EV_U32, .offset = offsetof(evtake_desk_batch, replies), .count = 1, .bounded = true,
     .low = 0, .high = EVTAKE_LINE_REPLIES},
};

static const ev_field add_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(evtake_count_add, key), .count = 1},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(evtake_count_add, amount), .count = 1},
    {.name = "mode", .scalar = EV_U16, .offset = offsetof(evtake_count_add, mode), .count = 1, .bounded = true,
     .low = 0, .high = EVTAKE_ADD_MAX_MODE},
    {.name = "serial", .scalar = EV_U16, .offset = offsetof(evtake_count_add, serial), .count = 1},
};

static const ev_field added_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(evtake_count_added, key), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(evtake_count_added, total), .count = 1},
};

static const ev_field note_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(evtake_mark_note, starts), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(evtake_mark_note, system), .count = 1},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(evtake_mark_note, reserved),
     .count = 1},
    {.name = "spare", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(evtake_mark_note, spare), .count = 1},
};

const ev_entry evtake_desk_ask_entry = {.name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = sizeof(evtake_desk_ask), .fields = ask_fields, .field_count = 4,
                                        .tail = EV_TAIL_TEXT, .tail_max_bytes = EVTAKE_NOTE_MAX};

const ev_entry evtake_desk_reply_entry = {.name = "desk.reply", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                          .fixed_bytes = sizeof(evtake_desk_reply), .fields = reply_fields,
                                          .field_count = 2};

static const ev_entry desk_unused_entry = {.name = "desk.unused", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                           .fixed_bytes = sizeof(evtake_desk_reply), .fields = reply_fields,
                                           .field_count = 2};

const ev_entry evtake_desk_batch_entry = {.name = "desk.batch", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                          .fixed_bytes = sizeof(evtake_desk_batch), .fields = batch_fields,
                                          .field_count = 3};

const ev_entry evtake_desk_line_entry = {.name = "desk.line", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(evtake_desk_batch), .fields = batch_fields,
                                         .field_count = 3};

const ev_entry evtake_count_add_entry = {.name = "count.add", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(evtake_count_add), .fields = add_fields,
                                         .field_count = 4};

const ev_entry evtake_count_added_entry = {.name = "count.added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                           .fixed_bytes = sizeof(evtake_count_added), .fields = added_fields,
                                           .field_count = 2};

const ev_entry evtake_mark_note_entry = {.name = "mark.note", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(evtake_mark_note), .fields = note_fields,
                                         .field_count = 4};

static const ev_entry *const mark_entries[] = {&evtake_mark_note_entry};

static const ev_catalog mark_library = {.name = "mark", .scope = EV_SCOPE_LIBRARY, .entries = mark_entries,
                                        .entry_count = 1};

static const ev_catalog *const listed_mark[] = {&mark_library};

static const ev_entry *const desk_entries[] = {&evtake_desk_ask_entry, &evtake_desk_reply_entry,
                                               &evtake_mark_note_entry, &desk_unused_entry,
                                               &evtake_desk_batch_entry, &evtake_desk_line_entry};

static const ev_catalog desk_catalog = {.name = "front.desk", .scope = 1, .entries = desk_entries, .entry_count = 6,
                                        .libraries = listed_mark, .library_count = 1};

static const ev_entry *const foreign_entries[] = {&evtake_count_add_entry, &evtake_count_added_entry};

static const ev_catalog front_foreign = {.name = "front.foreign", .scope = EV_SCOPE_FOREIGN,
                                         .entries = foreign_entries, .entry_count = 2};

static const ev_entry *const count_entries[] = {&evtake_count_add_entry, &evtake_count_added_entry,
                                                &evtake_mark_note_entry};

static const ev_catalog count_catalog = {.name = "tally.count", .scope = 1, .entries = count_entries,
                                         .entry_count = 3, .libraries = listed_mark, .library_count = 1};

static evtake_desk_book book_storage;
static evtake_count_totals totals_storage;

evtake_desk_book *evtake_book_state(void) {
    return &book_storage;
}

evtake_count_totals *evtake_totals_state(void) {
    return &totals_storage;
}

static const ev_bind desk_binds[] = {{.slot = 0, .kind = EVTAKE_DESK_REPLY}};

static const ev_instance desk_instances[] = {
    {.module = &evtake_desk_clerk_module, .state = &book_storage, .state_bytes = sizeof(evtake_desk_book),
     .binds = desk_binds, .bind_count = 1},
    {.module = &evtake_desk_binder_module},
    {.module = &evtake_desk_echo_module},
};

static const ev_instance count_instances[] = {
    {.module = &evtake_count_counter_module, .state = &totals_storage, .state_bytes = sizeof(evtake_count_totals)},
};

static const ev_subsystem desk_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = desk_instances, .instance_count = 3},
};

static const ev_subsystem count_subsystems[] = {
    {.name = "count", .catalog = &count_catalog, .instances = count_instances, .instance_count = 1},
};

static const ev_kind_ref front_inputs[] = {{.kind = EVTAKE_DESK_ASK, .entry = &evtake_desk_ask_entry},
                                           {.kind = EVTAKE_DESK_BATCH, .entry = &evtake_desk_batch_entry}};

static const ev_kind_ref front_outlets[] = {{.kind = EVTAKE_DESK_REPLY, .entry = &evtake_desk_reply_entry}};

static const ev_system front_system = {.name = "front", .subsystems = desk_subsystems, .subsystem_count = 1,
                                       .foreign = &front_foreign, .inputs = front_inputs, .input_count = 2,
                                       .outlets = front_outlets, .outlet_count = 1, .step_bytes = EVTAKE_STEP_BYTES,
                                       .inbox_bytes = 4096, .inbox_inputs = 8};

static const ev_system tally_system = {.name = "tally", .subsystems = count_subsystems, .subsystem_count = 1,
                                       .step_bytes = EVTAKE_STEP_BYTES};

static const ev_system *const app_systems[] = {&front_system, &tally_system};

static const ev_route app_routes[] = {
    {.from = EVTAKE_FRONT, .from_kind = EVTAKE_FRONT_ADD, .into = EVTAKE_TALLY, .into_kind = EVTAKE_COUNT_ADD,
     .entry = &evtake_count_add_entry},
    {.from = EVTAKE_TALLY, .from_kind = EVTAKE_COUNT_ADDED, .into = EVTAKE_FRONT, .into_kind = EVTAKE_FRONT_ADDED,
     .entry = &evtake_count_added_entry},
    {.from = EVTAKE_TALLY, .from_kind = EVTAKE_TALLY_MARK, .into = EVTAKE_FRONT, .into_kind = EVTAKE_DESK_MARK,
     .entry = &evtake_mark_note_entry},
};

const ev_application evtake_app = {.name = "evtake", .systems = app_systems, .system_count = 2,
                                   .routes = app_routes, .route_count = 3};
