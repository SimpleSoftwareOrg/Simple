#include "lib/sim/landline/landline_notes.h"

#include <string.h>

#include "lib/mod/landing/catalog/landing_checks.h"
#include "lib/sim/landline/landline_app.h"

static order_world_record records[ORDER_WORLD_RECORDS];
static uint32_t record_count;

static void note_door(order_world_record *record, const evhost_delivery *delivery) {
    landing_door door;
    memcpy(&door, delivery->payload, sizeof door);
    record->what = door.reason;
    record->why = door.state;
    record->project = door.project;
}

static void note_held(order_world_record *record, const evhost_delivery *delivery) {
    landing_held held;
    memcpy(&held, delivery->payload, sizeof held);
    record->what = held.why;
    record->change = held.change;
    record->project = held.project;
}

static void note_line(order_world_record *record, const evhost_delivery *delivery) {
    landing_opened opened;
    landing_opened_row row;
    landing_landed landed;
    if (record->kind == ORDER_WORLD_OPENED) {
        memcpy(&opened, delivery->payload, sizeof opened);
        memcpy(&row, delivery->payload + sizeof opened, sizeof row);
        record->change = row.change;
        record->number = opened.landing;
        record->project = opened.project;
    }
    if (record->kind == ORDER_WORLD_LANDED) {
        memcpy(&landed, delivery->payload, sizeof landed);
        record->number = landed.landing;
        record->project = landed.project;
    }
    if (record->kind == ORDER_WORLD_DOOR) note_door(record, delivery);
    if (record->kind == ORDER_WORLD_HELD) note_held(record, delivery);
}

static void note_proof(order_world_record *record, const evhost_delivery *delivery) {
    landing_asked asked;
    landing_told told;
    landing_said said;
    switch (record->kind) {
        case ORDER_WORLD_ASKED:
            memcpy(&asked, delivery->payload, sizeof asked);
            *record = (order_world_record){record->seq, record->kind, asked.form, asked.why, asked.change, asked.build, asked.project};
            break;
        case ORDER_WORLD_TOLD:
            memcpy(&told, delivery->payload, sizeof told);
            *record = (order_world_record){record->seq, record->kind, told.verdict, told.reason, 0, told.build, told.project};
            break;
        case ORDER_WORLD_SAID:
            memcpy(&said, delivery->payload, sizeof said);
            *record = (order_world_record){record->seq, record->kind, said.result, said.refusal, said.change, said.newest_landing, said.project};
            break;
        default: note_line(record, delivery); break;
    }
}

static void note_change(order_world_record *record, const evhost_delivery *delivery) {
    landing_left left;
    landing_offered offered;
    landing_answered answered;
    switch (record->kind) {
        case ORDER_WORLD_LEFT:
            memcpy(&left, delivery->payload, sizeof left);
            *record = (order_world_record){record->seq, record->kind, left.why, left.refusal, left.change, left.check, left.project};
            break;
        case ORDER_WORLD_OFFERED:
            memcpy(&offered, delivery->payload, sizeof offered);
            *record = (order_world_record){record->seq, record->kind, 0, 0, offered.change, offered.version, offered.project};
            break;
        case ORDER_WORLD_ANSWERED:
            memcpy(&answered, delivery->payload, sizeof answered);
            *record = (order_world_record){record->seq, record->kind, answered.result, answered.why, answered.change, answered.version, 0};
            break;
        default: note_proof(record, delivery); break;
    }
}

static bool is_common(uint16_t kind) {
    return kind == ORDER_WORLD_RUN_OVER || kind == ORDER_WORLD_FITTED || kind == ORDER_WORLD_ANSWERED || kind == ORDER_WORLD_JOINED;
}

void order_notes_clear(void) {
    record_count = 0;
}

bool order_notes_take(const evhost_delivery *delivery) {
    ev_bytes whole = {.bytes = delivery->payload, .len = delivery->head.len};
    if (delivery->head.kind >= ORDER_WORLD_BLOB_PART) return true;
    if (!landing_sound(order_app_entry(delivery->head.kind), whole) || record_count == ORDER_WORLD_RECORDS) return false;
    if (delivery->again || is_common(delivery->head.kind)) return true;
    order_world_record *record = &records[record_count];
    *record = (order_world_record){.seq = delivery->head.seq, .kind = delivery->head.kind};
    note_change(record, delivery);
    record_count++;
    return true;
}

uint32_t order_world_count(void) {
    return record_count;
}

const order_world_record *order_world_at(uint32_t index) {
    return &records[index];
}
