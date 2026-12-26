#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtake/tests/evtake_kit.h"

enum { FAN_KINDS = 18, FAN_LAST = EV_SCOPE_KINDS + FAN_KINDS, FAN_STEP_BYTES = 4096 };

enum { FAN_FIRST_RECORDS = FAN_KINDS + 1, FAN_RECORDS = FAN_FIRST_RECORDS + FAN_KINDS - 1, FAN_RECORD_BYTES = 56 };

typedef struct fan_payload {
    uint64_t value;
} fan_payload;

typedef struct fan_input {
    uint32_t value;
    uint32_t note_bytes;
} fan_input;

typedef struct fan_state {
    uint64_t count;
} fan_state;

static const ev_field fan_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = 0, .count = 1},
};

static const ev_field fan_input_fields[] = {
    {.name = "value", .scalar = EV_U32, .offset = offsetof(fan_input, value), .count = 1},
    {.name = "note_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(fan_input, note_bytes),
     .count = 1},
};

static const ev_entry fan_entry = {.name = "fan.item", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(fan_input), .fields = fan_input_fields, .field_count = 2,
                                   .tail = EV_TAIL_TEXT, .tail_max_bytes = 64};

static const ev_entry fan_k0 = {.name = "fan.k0", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8,
                                .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k1 = {.name = "fan.k1", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k2 = {.name = "fan.k2", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k3 = {.name = "fan.k3", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k4 = {.name = "fan.k4", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k5 = {.name = "fan.k5", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k6 = {.name = "fan.k6", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k7 = {.name = "fan.k7", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k8 = {.name = "fan.k8", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k9 = {.name = "fan.k9", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k10 = {.name = "fan.k10", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                 .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k11 = {.name = "fan.k11", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                 .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k12 = {.name = "fan.k12", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                 .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k13 = {.name = "fan.k13", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                 .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k14 = {.name = "fan.k14", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                 .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k15 = {.name = "fan.k15", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                 .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k16 = {.name = "fan.k16", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                 .fields = fan_fields, .field_count = 1};
static const ev_entry fan_k17 = {.name = "fan.k17", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = 8,
                                 .fields = fan_fields, .field_count = 1};

static const ev_entry *const unique_fan_entries[] = {
    &fan_entry, &fan_k0,  &fan_k1,  &fan_k2,  &fan_k3,  &fan_k4,  &fan_k5,  &fan_k6,  &fan_k7,  &fan_k8,
    &fan_k9,    &fan_k10, &fan_k11, &fan_k12, &fan_k13, &fan_k14, &fan_k15, &fan_k16, &fan_k17,
};

static void fan_handle(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    fan_payload item = {.value = 7};
    uint16_t kind = head->kind;
    (void)view;
    (void)payload;
    while (kind < FAN_LAST) {
        unsigned char *place;
        kind++;
        place = ev_reserve(out, kind, sizeof item);
        if (place == NULL) return;
        memcpy(place, &item, sizeof item);
        ev_commit(out);
    }
}

static void fan_fold(void *state, const ev_head *head, const unsigned char *payload) {
    fan_state *counter = state;
    (void)head;
    (void)payload;
    counter->count++;
}

static const ev_emit fan_emits[] = {
    {.kind = EV_SCOPE_KINDS + 1, .most = 1, .entry = &fan_k0},
    {.kind = EV_SCOPE_KINDS + 2, .most = 1, .entry = &fan_k1},
    {.kind = EV_SCOPE_KINDS + 3, .most = 1, .entry = &fan_k2},
    {.kind = EV_SCOPE_KINDS + 4, .most = 1, .entry = &fan_k3},
    {.kind = EV_SCOPE_KINDS + 5, .most = 1, .entry = &fan_k4},
    {.kind = EV_SCOPE_KINDS + 6, .most = 1, .entry = &fan_k5},
    {.kind = EV_SCOPE_KINDS + 7, .most = 1, .entry = &fan_k6},
    {.kind = EV_SCOPE_KINDS + 8, .most = 1, .entry = &fan_k7},
    {.kind = EV_SCOPE_KINDS + 9, .most = 1, .entry = &fan_k8},
    {.kind = EV_SCOPE_KINDS + 10, .most = 1, .entry = &fan_k9},
    {.kind = EV_SCOPE_KINDS + 11, .most = 1, .entry = &fan_k10},
    {.kind = EV_SCOPE_KINDS + 12, .most = 1, .entry = &fan_k11},
    {.kind = EV_SCOPE_KINDS + 13, .most = 1, .entry = &fan_k12},
    {.kind = EV_SCOPE_KINDS + 14, .most = 1, .entry = &fan_k13},
    {.kind = EV_SCOPE_KINDS + 15, .most = 1, .entry = &fan_k14},
    {.kind = EV_SCOPE_KINDS + 16, .most = 1, .entry = &fan_k15},
    {.kind = EV_SCOPE_KINDS + 17, .most = 1, .entry = &fan_k16},
    {.kind = EV_SCOPE_KINDS + 18, .most = 1, .entry = &fan_k17},
};

static const ev_handler fan_handlers[] = {
    {.kind = EV_SCOPE_KINDS, .least = 8, .entry = &fan_entry, .handle = fan_handle, .emits = fan_emits,
     .emit_count = FAN_KINDS},
    {.kind = EV_SCOPE_KINDS + 1, .least = 8, .entry = &fan_k0, .handle = fan_handle, .emits = fan_emits + 1,
     .emit_count = FAN_KINDS - 1},
};

static const ev_fold fan_folds[] = {
    {.kind = EV_SCOPE_KINDS, .least = 8, .entry = &fan_entry, .fold = fan_fold},
};

static const ev_selector fan_selectors[] = {
    {.name = "fan.count", .offset = 0, .bytes = sizeof(fan_state), .folds = fan_folds, .fold_count = 1},
};

static const ev_module fan_module = {.name = "fan.mod", .handlers = fan_handlers, .handler_count = 2,
                                     .selectors = fan_selectors, .selector_count = 1,
                                     .state_bytes = sizeof(fan_state)};

static fan_state fan_storage;

static const ev_instance fan_instances[] = {
    {.module = &fan_module, .state = &fan_storage, .state_bytes = sizeof(fan_state)},
};

static const ev_catalog fan_catalog = {.name = "box.fan", .scope = 1, .entries = unique_fan_entries,
                                       .entry_count = FAN_KINDS + 1};

static const ev_subsystem fan_subsystems[] = {
    {.name = "fan", .catalog = &fan_catalog, .instances = fan_instances, .instance_count = 1},
};

static const ev_kind_ref fan_inputs[] = {{.kind = EV_SCOPE_KINDS, .entry = &fan_entry}};

static const ev_system fan_system = {.name = "box", .subsystems = fan_subsystems, .subsystem_count = 1,
                                     .inputs = fan_inputs, .input_count = 1, .step_bytes = FAN_STEP_BYTES,
                                     .inbox_bytes = 256, .inbox_inputs = 4};

static const ev_system *const fan_systems[] = {&fan_system};

static const ev_application fan_app = {.name = "fan", .systems = fan_systems, .system_count = 1};

static evtake_kit kit;
static evtake_snapshot before;
static _Alignas(8) unsigned char sample[EVTAKE_KIT_AREA_BYTES];

static void t_more_records_than_declared_are_refused(ctest_t *test) {
    evtake_desk_ask ask = {.key = 10, .amount = 5, .mode = EVTAKE_ASK_BOTH, .note_bytes = 0};
    evtake_desk_reply reply = {.key = 10, .total = 5};
    evtake_kit_buf buf = {.bytes = sample, .offset = 0, .cap = sizeof sample};
    ev_head head;
    CHECK(test, evtake_kit_open(&kit, &evtake_app));
    evtake_kit_ask(&kit, &ask, NULL);
    head = kit.input.head;
    CHECK(test, evtake_kit_append_event(&buf, EVTAKE_FRONT + 1u, &head, &ask) > 0);
    head = (ev_head){.len = sizeof reply, .kind = EVTAKE_DESK_REPLY, .reserved = 0,
                     .seq = EVTAKE_KIT_SEQ + 1u, .cause = EVTAKE_KIT_SEQ, .time_us = evtake_kit_time};
    CHECK(test, evtake_kit_append_event(&buf, EVTAKE_FRONT + 1u, &head, &reply) > 0);
    head.seq = EVTAKE_KIT_SEQ + 2u;
    CHECK(test, evtake_kit_append_event(&buf, EVTAKE_FRONT + 1u, &head, &reply) > 0);
    evtake_kit_save(&kit, &before);
    CHECK(test, buf.offset <= evplan_step_bound(&kit.plan, EVTAKE_FRONT, EVTAKE_DESK_ASK, false));
    CHECK(test, evtake_kit_take(&kit, sample, buf.offset, &kit.report) == EVTAKE_TOO_MANY);
    CHECK(test, kit.report.record == 2u);
    CHECK(test, evtake_kit_same(&kit, &before));
    CHECK(test, evtake_kit_guards_hold(&kit));
}

static void t_bytes_at_step_bound_are_accepted(ctest_t *test) {
    evtake_desk_ask ask = {.key = 10, .amount = 5, .mode = EVTAKE_ASK_BOTH, .note_bytes = EVTAKE_NOTE_MAX};
    unsigned char tail[EVTAKE_NOTE_MAX];
    uint64_t bound;
    uint32_t len;
    memset(tail, 'x', sizeof tail);
    CHECK(test, evtake_kit_open(&kit, &evtake_app));
    evtake_kit_ask(&kit, &ask, tail);
    bound = evplan_step_bound(&kit.plan, EVTAKE_FRONT, EVTAKE_DESK_ASK, false);
    evtake_kit_save(&kit, &before);
    CHECK(test, evtake_kit_run(&kit) == EVSTEP_DONE);
    len = kit.step_result.bytes;
    CHECK(test, (uint64_t)len == bound);
    memcpy(sample, kit.area.bytes, len);
    evtake_kit_restore(&kit, &before);
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_OK);
    CHECK(test, kit.area.used == len);
    CHECK(test, evtake_kit_guards_hold(&kit));
}

static void t_bytes_over_step_bound_are_refused(ctest_t *test) {
    evtake_desk_ask ask = {.key = 10, .amount = 5, .mode = EVTAKE_ASK_BOTH, .note_bytes = 0};
    evtake_desk_reply reply = {.key = 10, .total = 5};
    evtake_kit_buf buf = {.bytes = sample, .offset = 0, .cap = sizeof sample};
    uint64_t bound;
    ev_head head;
    CHECK(test, evtake_kit_open(&kit, &evtake_app));
    evtake_kit_ask(&kit, &ask, NULL);
    bound = evplan_step_bound(&kit.plan, EVTAKE_FRONT, EVTAKE_DESK_ASK, false);
    head = kit.input.head;
    CHECK(test, evtake_kit_append_event(&buf, EVTAKE_FRONT + 1u, &head, &ask) > 0);
    while (buf.offset <= bound) {
        head = (ev_head){.len = sizeof reply, .kind = EVTAKE_DESK_REPLY, .reserved = 0,
                         .seq = EVTAKE_KIT_SEQ + (buf.offset / 64u), .cause = EVTAKE_KIT_SEQ,
                         .time_us = evtake_kit_time};
        CHECK(test, evtake_kit_append_event(&buf, EVTAKE_FRONT + 1u, &head, &reply) > 0);
    }
    evtake_kit_save(&kit, &before);
    CHECK(test, evtake_kit_take(&kit, sample, buf.offset, &kit.report) == EVTAKE_BOUND);
    CHECK(test, kit.report.record == EVTAKE_NO_RECORD);
    CHECK(test, evtake_kit_same(&kit, &before));
    CHECK(test, evtake_kit_guards_hold(&kit));
}

static void t_area_room_edge_is_checked(ctest_t *test) {
    uint32_t len = evtake_kit_make_sample(&kit, sample, sizeof sample);
    evtake_kit_save(&kit, &before);
    kit.area.cap = len - 1u;
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_NO_ROOM);
    CHECK(test, kit.report.record == EVTAKE_NO_RECORD);
    CHECK(test, evtake_kit_same(&kit, &before));
    kit.area.cap = len;
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_OK);
    CHECK(test, kit.area.used == len);
    evtake_kit_restore(&kit, &before);
    kit.area.used = EV_ALIGN;
    evtake_kit_save(&kit, &before);
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_NO_ROOM);
    CHECK(test, evtake_kit_same(&kit, &before));
    kit.area.cap = len + EV_ALIGN;
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_OK);
    CHECK(test, evtake_kit_guards_hold(&kit));
}

static uint32_t setup_fan(void) {
    fan_input start = {.value = 7, .note_bytes = 0};
    if (!evtake_kit_open(&kit, &fan_app)) return 0;
    memcpy(kit.payload, &start, sizeof start);
    kit.input = (evstep_input){.system = 0,
                               .stored = false,
                               .origin = NULL,
                               .head = {.len = sizeof start, .kind = EV_SCOPE_KINDS, .reserved = 0,
                                        .seq = EVTAKE_KIT_SEQ, .cause = 0, .time_us = evtake_kit_time},
                               .payload = kit.payload};
    return evtake_kit_run_sample(&kit, sample, sizeof sample);
}

static bool repeated_last_kind_is_refused(uint32_t records, uint64_t cause) {
    fan_payload item = {.value = 7};
    evtake_kit_buf buf = {.bytes = sample, .offset = records * FAN_RECORD_BYTES, .cap = sizeof sample};
    ev_head head = {.len = sizeof item, .kind = FAN_LAST, .reserved = 0, .seq = EVTAKE_KIT_SEQ + records,
                    .cause = cause, .time_us = evtake_kit_time};
    if (evtake_kit_append_event(&buf, 1, &head, &item) == 0) return false;
    if (evtake_kit_take(&kit, sample, buf.offset, &kit.report) != EVTAKE_TOO_MANY) return false;
    return kit.report.record == records && fan_storage.count == 0 && kit.area.used == 0;
}

static void t_more_than_sixteen_kinds_per_cause(ctest_t *test) {
    uint32_t len = setup_fan();
    CHECK(test, len == FAN_RECORDS * FAN_RECORD_BYTES);
    CHECK(test, repeated_last_kind_is_refused(FAN_FIRST_RECORDS, EVTAKE_KIT_SEQ));
    CHECK(test, setup_fan() == len);
    CHECK(test, evtake_kit_take(&kit, sample, FAN_FIRST_RECORDS * FAN_RECORD_BYTES, &kit.report) == EVTAKE_OK);
    CHECK(test, kit.report.records == FAN_FIRST_RECORDS);
    CHECK(test, fan_storage.count == 1u);
}

static void t_more_than_sixteen_kinds_of_a_second_parent(ctest_t *test) {
    uint32_t len = setup_fan();
    CHECK(test, len == FAN_RECORDS * FAN_RECORD_BYTES);
    CHECK(test, fan_storage.count == 0);
    CHECK(test, repeated_last_kind_is_refused(FAN_RECORDS, EVTAKE_KIT_SEQ + 1u));
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_OK);
    CHECK(test, kit.report.records == FAN_RECORDS);
    CHECK(test, memcmp(kit.area.bytes, sample, len) == 0);
    CHECK(test, fan_storage.count == 1u);
}

CTEST_SUITE("evtake_limits",
            {"more_records_than_declared_are_refused", t_more_records_than_declared_are_refused},
            {"bytes_at_step_bound_are_accepted", t_bytes_at_step_bound_are_accepted},
            {"bytes_over_step_bound_are_refused", t_bytes_over_step_bound_are_refused},
            {"area_room_edge_is_checked", t_area_room_edge_is_checked},
            {"more_than_sixteen_kinds_per_cause", t_more_than_sixteen_kinds_per_cause},
            {"more_than_sixteen_kinds_of_a_second_parent", t_more_than_sixteen_kinds_of_a_second_parent})
