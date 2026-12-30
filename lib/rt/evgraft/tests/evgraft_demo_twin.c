#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

const evgraft_twin_data evgraft_twin_bundle = {
    .ask_fields = {
        {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_ask_ev, request), .count = 1},
        {.name = "amount", .scalar = EV_I64, .offset = offsetof(graft_ask_ev, amount), .count = 1},
    },
    .wait_fields = {
        {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_waiting_ev, request), .count = 1},
    },
    .answer_fields = {
        {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_answer_ev, request), .count = 1},
        {.name = "total", .scalar = EV_I64, .offset = offsetof(graft_answer_ev, total), .count = 1},
    },
    .add_fields = {
        {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_add_ev, request), .count = 1},
        {.name = "amount", .scalar = EV_I64, .offset = offsetof(graft_add_ev, amount), .count = 1},
    },
    .added_fields = {
        {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_added_ev, request), .count = 1},
        {.name = "total", .scalar = EV_I64, .offset = offsetof(graft_added_ev, total), .count = 1},
    },
    .refused_fields = {
        {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_refused_ev, request), .count = 1},
        {.name = "reason", .scalar = EV_U32, .offset = offsetof(graft_refused_ev, reason), .count = 1},
        {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(graft_refused_ev, reserved),
         .count = 1},
    },
    .roll_fields = {
        {.name = "starts", .scalar = EV_U64, .offset = offsetof(graft_roll_ev, starts), .count = 1},
        {.name = "system", .scalar = EV_U16, .offset = offsetof(graft_roll_ev, system), .count = 1},
        {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(graft_roll_ev, reserved),
         .count = 3},
    },
    .ask_entry = {.name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(graft_ask_ev),
                  .fields = evgraft_twin_bundle.ask_fields, .field_count = 2},
    .waiting_entry = {.name = "desk.waiting", .border = EV_INTERNAL, .use = EV_CONSUMED,
                      .fixed_bytes = sizeof(graft_waiting_ev), .fields = evgraft_twin_bundle.wait_fields,
                      .field_count = 1},
    .answer_entry = {.name = "desk.answer", .border = EV_INTERNAL, .use = EV_CONSUMED,
                     .fixed_bytes = sizeof(graft_answer_ev), .fields = evgraft_twin_bundle.answer_fields,
                     .field_count = 2},
    .roll_entry = {.name = "roll.present", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                   .fixed_bytes = sizeof(graft_roll_ev), .fields = evgraft_twin_bundle.roll_fields, .field_count = 3},
    .add_entry = {.name = "counts.add", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(graft_add_ev),
                  .fields = evgraft_twin_bundle.add_fields, .field_count = 2},
    .added_entry = {.name = "counts.added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                    .fixed_bytes = sizeof(graft_added_ev), .fields = evgraft_twin_bundle.added_fields,
                    .field_count = 2},
    .refused_entry = {.name = "counts.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                      .fixed_bytes = sizeof(graft_refused_ev), .fields = evgraft_twin_bundle.refused_fields,
                      .field_count = 3},
    .roll_entries = {&evgraft_twin_bundle.roll_entry},
    .roll_lib = {.name = "roll", .scope = EV_SCOPE_LIBRARY, .entries = evgraft_twin_bundle.roll_entries,
                 .entry_count = 1},
    .listed_roll = {&evgraft_twin_bundle.roll_lib},
    .desk_entries = {&evgraft_twin_bundle.ask_entry, &evgraft_twin_bundle.waiting_entry,
                     &evgraft_twin_bundle.answer_entry, &evgraft_twin_bundle.roll_entry},
    .desk_catalog = {.name = "kiosk.desk", .scope = 1, .entries = evgraft_twin_bundle.desk_entries, .entry_count = 4,
                     .libraries = evgraft_twin_bundle.listed_roll, .library_count = 1},
    .foreign_entries = {&evgraft_twin_bundle.add_entry, &evgraft_twin_bundle.added_entry,
                        &evgraft_twin_bundle.refused_entry},
    .foreign_catalog = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN,
                        .entries = evgraft_twin_bundle.foreign_entries, .entry_count = 3},
    .desk_slots = {&evgraft_twin_bundle.ask_entry, &evgraft_twin_bundle.waiting_entry,
                   &evgraft_twin_bundle.answer_entry, &evgraft_twin_bundle.add_entry,
                   &evgraft_twin_bundle.added_entry, &evgraft_twin_bundle.roll_entry,
                   &evgraft_twin_bundle.refused_entry},
    .desk_ask_emits = {
        {.kind = GRAFT_SLOT_1, .most = 1, .entry = &evgraft_twin_bundle.waiting_entry},
        {.kind = GRAFT_SLOT_3, .most = 1, .entry = &evgraft_twin_bundle.add_entry},
    },
    .desk_added_emits = {
        {.kind = GRAFT_SLOT_2, .most = 1, .entry = &evgraft_twin_bundle.answer_entry},
    },
    .desk_handlers = {
        {.kind = GRAFT_SLOT_0, .least = sizeof(graft_ask_ev), .entry = &evgraft_twin_bundle.ask_entry,
         .handle = evgraft_demo_handle_ask, .emits = evgraft_twin_bundle.desk_ask_emits, .emit_count = 2},
        {.kind = GRAFT_SLOT_4, .least = sizeof(graft_added_ev), .entry = &evgraft_twin_bundle.added_entry,
         .handle = evgraft_demo_handle_added, .emits = evgraft_twin_bundle.desk_added_emits, .emit_count = 1},
    },
    .desk_folds = {
        {.kind = GRAFT_SLOT_0, .least = sizeof(graft_ask_ev), .entry = &evgraft_twin_bundle.ask_entry,
         .fold = evgraft_demo_fold_ask},
        {.kind = GRAFT_SLOT_1, .least = sizeof(graft_waiting_ev), .entry = &evgraft_twin_bundle.waiting_entry,
         .fold = evgraft_demo_fold_noop},
        {.kind = GRAFT_SLOT_4, .least = sizeof(graft_added_ev), .entry = &evgraft_twin_bundle.added_entry,
         .fold = evgraft_demo_fold_added},
        {.kind = GRAFT_SLOT_6, .least = sizeof(graft_refused_ev), .entry = &evgraft_twin_bundle.refused_entry,
         .fold = evgraft_demo_fold_noop},
    },
    .desk_selectors = {
        {.name = "desk.book", .offset = 0, .bytes = GRAFT_DESK_STATE_BYTES, .folds = evgraft_twin_bundle.desk_folds,
         .fold_count = 4},
    },
    .desk_reads = {{.selector = "desk.book", .bytes = GRAFT_DESK_STATE_BYTES}},
    .desk_module = {.name = "desk.clerk", .handlers = evgraft_twin_bundle.desk_handlers, .handler_count = 2,
                    .reads = evgraft_twin_bundle.desk_reads, .read_count = 1,
                    .selectors = evgraft_twin_bundle.desk_selectors, .selector_count = 1,
                    .slots = evgraft_twin_bundle.desk_slots, .slot_count = 7, .state_bytes = GRAFT_DESK_STATE_BYTES,
                    .scratch_bytes = 64},
    .roll_slots = {&evgraft_twin_bundle.roll_entry},
    .roll_folds = {
        {.kind = GRAFT_SLOT_0, .least = sizeof(graft_roll_ev), .entry = &evgraft_twin_bundle.roll_entry,
         .fold = evgraft_demo_fold_roll},
    },
    .roll_selectors = {
        {.name = "roll.label", .offset = 0, .bytes = GRAFT_ROLL_STATE_BYTES, .folds = evgraft_twin_bundle.roll_folds,
         .fold_count = 1},
    },
    .roll_module = {.name = "roll.card", .selectors = evgraft_twin_bundle.roll_selectors, .selector_count = 1,
                    .slots = evgraft_twin_bundle.roll_slots, .slot_count = 1, .state_bytes = GRAFT_ROLL_STATE_BYTES},
    .book_folds = {
        {.kind = GRAFT_FOREIGN_ADDED, .least = sizeof(graft_added_ev), .entry = &evgraft_twin_bundle.added_entry,
         .fold = evgraft_demo_fold_added},
    },
    .book_selectors = {
        {.name = "kiosk.totals", .offset = 0, .bytes = GRAFT_BOOK_STATE_BYTES, .folds = evgraft_twin_bundle.book_folds,
         .fold_count = 1},
    },
    .book_module = {.name = "kiosk.totals", .selectors = evgraft_twin_bundle.book_selectors, .selector_count = 1,
                    .state_bytes = GRAFT_BOOK_STATE_BYTES},
    .roll_initial = {5, 0, 0, 0, 0, 0, 0, 0, 'k', 'i', 'o', 's', 'k', 0, 0, 0},
    .kiosk_roll_binds = {{.slot = 0, .kind = GRAFT_DESK_ROLL}},
    .kiosk_instances = {
        {.module = &evgraft_twin_bundle.desk_module, .state = NULL, .state_bytes = GRAFT_DESK_STATE_BYTES},
        {.module = &evgraft_twin_bundle.roll_module, .state = NULL, .initial = evgraft_twin_bundle.roll_initial,
         .state_bytes = GRAFT_ROLL_STATE_BYTES, .binds = evgraft_twin_bundle.kiosk_roll_binds, .bind_count = 1},
    },
    .kiosk_shared = {
        {.module = &evgraft_twin_bundle.book_module, .state = NULL, .state_bytes = GRAFT_BOOK_STATE_BYTES},
    },
    .kiosk_subs = {
        {.name = "desk", .catalog = &evgraft_twin_bundle.desk_catalog, .instances = evgraft_twin_bundle.kiosk_instances,
         .instance_count = 2},
    },
    .kiosk_inputs = {{.kind = GRAFT_DESK_ASK, .entry = &evgraft_twin_bundle.ask_entry}},
    .kiosk_outlets = {{.kind = GRAFT_DESK_ANSWER, .entry = &evgraft_twin_bundle.answer_entry}},
    .kiosk = {.name = "kiosk", .subsystems = evgraft_twin_bundle.kiosk_subs, .subsystem_count = 1,
              .foreign = &evgraft_twin_bundle.foreign_catalog, .shared = evgraft_twin_bundle.kiosk_shared,
              .shared_count = 1, .inputs = evgraft_twin_bundle.kiosk_inputs, .input_count = 1,
              .outlets = evgraft_twin_bundle.kiosk_outlets, .outlet_count = 1, .step_bytes = 1024,
              .inbox_bytes = 4096, .inbox_inputs = 32},
};

const evgraft_export evgraft_twin_export = {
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
    .system = &evgraft_twin_bundle.kiosk,
};

void evgraft_twin_copy(evgraft_twin_data *dst) {
    const unsigned char *from = (const unsigned char *)&evgraft_twin_bundle;
    unsigned char *into = (unsigned char *)dst;
    uintptr_t start;
    uintptr_t base;
    uintptr_t word;
    memcpy(&start, &from, sizeof start);
    memcpy(&base, &into, sizeof base);
    for (size_t off = 0; off < sizeof *dst; off += sizeof word) {
        memcpy(&word, from + off, sizeof word);
        if (word >= start && word - start < sizeof *dst) word = base + (word - start);
        memcpy(into + off, &word, sizeof word);
    }
}

void evgraft_twin_grow(evgraft_twin_grown *dst) {
    evgraft_twin_copy(&dst->base);
    dst->extra_fields[0] = (ev_field){.name = "mark", .scalar = EV_U64, .offset = 0, .count = 1};
    dst->extra_fields[1] = (ev_field){.name = "rows", .scalar = EV_U32, .role = EV_TAIL_COUNT, .offset = 8, .count = 1};
    dst->extra_fields[2] = (ev_field){.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = 12,
                                      .count = 1};
    dst->extra_tail_fields[0] = (ev_field){.name = "value", .scalar = EV_U64, .offset = 0, .count = 1};
    dst->extra_entry = (ev_entry){.name = "desk.extra", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                  .fixed_bytes = 16, .fields = dst->extra_fields, .field_count = 3,
                                  .tail = EV_TAIL_RECORDS, .tail_max_bytes = 64, .tail_record_bytes = 8,
                                  .tail_fields = dst->extra_tail_fields, .tail_field_count = 1};
    memcpy(dst->entries, dst->base.desk_entries, sizeof dst->base.desk_entries);
    dst->entries[4] = &dst->extra_entry;
    dst->base.desk_catalog.entries = dst->entries;
    dst->base.desk_catalog.entry_count = 5;
}
