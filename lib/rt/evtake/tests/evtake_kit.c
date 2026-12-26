#include <string.h>

#include "lib/rt/evtake/tests/evtake_kit.h"

const int64_t evtake_kit_time = 1767225600123456;

void evtake_kit_store16(unsigned char *place, uint16_t value) {
    memcpy(place, &value, sizeof value);
}

void evtake_kit_store32(unsigned char *place, uint32_t value) {
    memcpy(place, &value, sizeof value);
}

void evtake_kit_store64(unsigned char *place, uint64_t value) {
    memcpy(place, &value, sizeof value);
}

void evtake_kit_reset_area(evtake_kit *kit) {
    memset(kit->arena, EVTAKE_KIT_GUARD, EVTAKE_KIT_GUARD_BYTES);
    memset(kit->arena + EVTAKE_KIT_GUARD_BYTES, 0, EVTAKE_KIT_AREA_BYTES);
    memset(kit->arena + EVTAKE_KIT_GUARD_BYTES + EVTAKE_KIT_AREA_BYTES, EVTAKE_KIT_GUARD, EVTAKE_KIT_GUARD_BYTES);
    kit->area = (evstep_area){.bytes = kit->arena + EVTAKE_KIT_GUARD_BYTES, .used = 0, .cap = EVTAKE_KIT_AREA_BYTES};
}

bool evtake_kit_open(evtake_kit *kit, const ev_application *application) {
    evplan_args args = {.application = application,
                        .mode = EVWIRE_STRICT,
                        .tables = {.kinds = kit->kinds,
                                   .kind_cap = EVTAKE_KIT_KINDS,
                                   .refs = kit->refs,
                                   .ref_cap = EVTAKE_KIT_REFS,
                                   .instances = kit->instances,
                                   .instance_cap = EVTAKE_KIT_INSTANCES}};
    memset(kit, 0, sizeof *kit);
    kit->built = evplan_build(&kit->plan, &args, &kit->wiring);
    if (kit->built != EVPLAN_OK) return false;
    kit->engine = (evstep_engine){.plan = &kit->plan, .check_states = true};
    evtake_kit_reset_area(kit);
    return true;
}

enum { EVTAKE_ASK_FIXED_BYTES = 16 };
_Static_assert(sizeof(evtake_desk_ask) == EVTAKE_ASK_FIXED_BYTES, "desk.ask fixed size is 16 bytes");

void evtake_kit_ask(evtake_kit *kit, const evtake_desk_ask *ask, const unsigned char *tail) {
    uint32_t len = EVTAKE_ASK_FIXED_BYTES + ask->note_bytes;
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, ask, sizeof *ask);
    if (tail != NULL && ask->note_bytes > 0) memcpy(kit->payload + sizeof *ask, tail, ask->note_bytes);
    kit->input = (evstep_input){.system = EVTAKE_FRONT,
                                .stored = false,
                                .origin = NULL,
                                .head = {.len = len, .kind = EVTAKE_DESK_ASK, .reserved = 0, .seq = EVTAKE_KIT_SEQ,
                                         .cause = 0, .time_us = evtake_kit_time},
                                .payload = kit->payload};
}

void evtake_kit_mark(evtake_kit *kit, const evtake_mark_note *note, uint64_t origin_seq) {
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, note, sizeof *note);
    kit->origin = (rawfile_origin){.system = EVTAKE_TALLY + 1u, .seq = origin_seq, .offset = 64, .crc = 0};
    kit->input = (evstep_input){.system = EVTAKE_FRONT,
                                .stored = false,
                                .origin = &kit->origin,
                                .head = {.len = sizeof *note, .kind = EVTAKE_DESK_MARK, .reserved = 0,
                                         .seq = EVTAKE_KIT_SEQ, .cause = 0, .time_us = evtake_kit_time},
                                .payload = kit->payload};
}

void evtake_kit_add(evtake_kit *kit, const evtake_count_add *add, uint64_t origin_seq) {
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, add, sizeof *add);
    kit->origin = (rawfile_origin){.system = EVTAKE_FRONT + 1u, .seq = origin_seq, .offset = 128, .crc = 0};
    kit->input = (evstep_input){.system = EVTAKE_TALLY,
                                .stored = false,
                                .origin = &kit->origin,
                                .head = {.len = sizeof *add, .kind = EVTAKE_COUNT_ADD, .reserved = 0,
                                         .seq = EVTAKE_KIT_SEQ, .cause = 0, .time_us = evtake_kit_time},
                                .payload = kit->payload};
}

void evtake_kit_batch(evtake_kit *kit, const evtake_desk_batch *batch) {
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, batch, sizeof *batch);
    kit->input = (evstep_input){.system = EVTAKE_FRONT,
                                .stored = false,
                                .origin = NULL,
                                .head = {.len = sizeof *batch, .kind = EVTAKE_DESK_BATCH, .reserved = 0,
                                         .seq = EVTAKE_KIT_SEQ, .cause = 0, .time_us = evtake_kit_time},
                                .payload = kit->payload};
}

void evtake_kit_refusal(evtake_kit *kit, uint64_t origin_seq) {
    ev_step_refused refused = {.at_seq = origin_seq, .origin_seq = 9, .reason = EV_REFUSED_OPEN_RESERVATION,
                               .module = 0, .kind = EVTAKE_COUNT_ADD, .emit_kind = EV_NO_KIND,
                               .origin_system = EVTAKE_FRONT + 1u};
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, &refused, sizeof refused);
    kit->origin = (rawfile_origin){.system = EVTAKE_TALLY + 1u, .seq = origin_seq, .offset = 192, .crc = 0};
    kit->input = (evstep_input){.system = EVTAKE_FRONT,
                                .stored = false,
                                .origin = &kit->origin,
                                .head = {.len = sizeof refused, .kind = EV_KIND_STEP_REFUSED, .reserved = 0,
                                         .seq = EVTAKE_KIT_SEQ, .cause = 0, .time_us = evtake_kit_time},
                                .payload = kit->payload};
}

void evtake_kit_started(evtake_kit *kit, uint16_t system, uint64_t starts) {
    ev_started started = {.starts = starts};
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, &started, sizeof started);
    kit->input = (evstep_input){.system = system,
                                .stored = false,
                                .origin = NULL,
                                .head = {.len = sizeof started, .kind = EV_KIND_STARTED, .reserved = 0,
                                         .seq = EVTAKE_KIT_SEQ, .cause = 0, .time_us = evtake_kit_time},
                                .payload = kit->payload};
}

evstep_rc evtake_kit_run(evtake_kit *kit) {
    return evstep_run(&kit->engine, &kit->input, &kit->area, &kit->step_result);
}

evtake_rc evtake_kit_take(evtake_kit *kit, const unsigned char *bytes, uint32_t len, evtake_report *report) {
    evtake_args args = {.plan = &kit->plan,
                        .input = &kit->input,
                        .bytes = bytes,
                        .bytes_len = len,
                        .area = &kit->area};
    return evtake_take(&args, report);
}

void evtake_kit_save(const evtake_kit *kit, evtake_snapshot *snap) {
    memcpy(&snap->book, evtake_book_state(), sizeof snap->book);
    memcpy(&snap->totals, evtake_totals_state(), sizeof snap->totals);
    snap->used = kit->area.used;
    memcpy(snap->area, kit->area.bytes, EVTAKE_KIT_AREA_BYTES);
}

void evtake_kit_restore(evtake_kit *kit, const evtake_snapshot *snap) {
    memcpy(evtake_book_state(), &snap->book, sizeof snap->book);
    memcpy(evtake_totals_state(), &snap->totals, sizeof snap->totals);
    kit->area.used = snap->used;
    memcpy(kit->area.bytes, snap->area, EVTAKE_KIT_AREA_BYTES);
}

bool evtake_kit_same(const evtake_kit *kit, const evtake_snapshot *snap) {
    if (memcmp(evtake_book_state(), &snap->book, sizeof snap->book) != 0) return false;
    if (memcmp(evtake_totals_state(), &snap->totals, sizeof snap->totals) != 0) return false;
    if (kit->area.used != snap->used) return false;
    return memcmp(kit->area.bytes, snap->area, EVTAKE_KIT_AREA_BYTES) == 0;
}

static bool all_guard(const unsigned char *bytes) {
    for (uint32_t index = 0; index < EVTAKE_KIT_GUARD_BYTES; index++) {
        if (bytes[index] != EVTAKE_KIT_GUARD) return false;
    }
    return true;
}

bool evtake_kit_guards_hold(const evtake_kit *kit) {
    return all_guard(kit->arena) && all_guard(kit->arena + EVTAKE_KIT_GUARD_BYTES + EVTAKE_KIT_AREA_BYTES);
}

uint32_t evtake_kit_append_event(evtake_kit_buf *buffer, uint16_t system, const ev_head *head, const void *payload) {
    rawfile_event event = {.system = system, .origin = NULL, .head = *head};
    uint32_t size = rawfile_put_event(buffer->bytes + buffer->offset, buffer->cap - buffer->offset, &event);
    if (size == 0) return 0;
    if (head->len > 0 && payload != NULL) {
        memcpy(buffer->bytes + buffer->offset + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, payload, head->len);
    }
    if (!rawfile_seal(buffer->bytes + buffer->offset, size)) return 0;
    buffer->offset += size;
    return size;
}

uint32_t evtake_kit_run_sample(evtake_kit *kit, unsigned char *bytes, uint32_t cap) {
    uint32_t len;
    if (evtake_kit_run(kit) != EVSTEP_DONE) return 0;
    len = kit->step_result.bytes;
    if (len > cap) return 0;
    memcpy(bytes, kit->area.bytes, len);
    for (uint16_t system = 0; system < evplan_system_count(&kit->plan); system++) {
        evplan_clear_states(&kit->plan, system);
    }
    evtake_kit_reset_area(kit);
    return len;
}

uint32_t evtake_kit_make_sample(evtake_kit *kit, unsigned char *bytes, uint32_t cap) {
    evtake_desk_ask ask = {.key = 77, .amount = 15, .mode = EVTAKE_ASK_BOTH, .note_bytes = 5};
    unsigned char tail[5] = {'h', 'e', 'l', 'l', 'o'};
    if (!evtake_kit_open(kit, &evtake_app)) return 0;
    evtake_kit_ask(kit, &ask, tail);
    return evtake_kit_run_sample(kit, bytes, cap);
}
