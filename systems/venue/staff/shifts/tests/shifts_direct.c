#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_direct.h"

#include <string.h>

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    direct_sink *sink = out->host;
    uint32_t index = sink->reserves++;
    if (index >= DIRECT_RECORDS || length > DIRECT_RECORD_BYTES) return NULL;
    sink->kinds[index] = kind;
    sink->lengths[index] = length;
    return sink->bytes[index];
}

static void direct_commit(ev_out *out) {
    direct_sink *sink = out->host;
    sink->commits++;
}

static const ev_handler *direct_find(uint16_t kind) {
    for (uint32_t index = 0; index < shifts_module.handler_count; index++) {
        if (shifts_module.handlers[index].kind == kind) return &shifts_module.handlers[index];
    }
    return NULL;
}

static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit};

void shifts_direct_run(const direct_call *call, direct_sink *sink) {
    ev_view_read reads[2] = {{.state = call->roster, .bytes = sizeof(shifts_roster)},
                             {.state = call->calendar, .bytes = sizeof(venue_calendar_calendar)}};
    ev_view view = {.reads = reads, .read_count = 2, .tail = call->tail, .tail_bytes = call->tail_bytes};
    ev_out out = {.ops = &direct_out_ops, .host = sink};
    ev_head head = {.len = call->payload_bytes, .kind = call->kind, .seq = 1, .time_us = call->time_us};
    const ev_handler *handler = direct_find(call->kind);
    memset(sink, 0, sizeof *sink);
    if (handler != NULL) handler->handle(&view, &head, call->payload, &out);
}

static void shifts_fold_events(shifts_roster *roster, const ev_head *head, const unsigned char *raw) {
    if (head->kind == STAFF_SHIFTS_EVENT_FROZEN) {
        staff_frozen event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_event_frozen(roster, head, &event);
    } else if (head->kind == STAFF_SHIFTS_REJECTED) {
        staff_shift_refusal event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_rejected(roster, head, &event);
    } else if (head->kind == SHIFTS_SLOT_EVENT_SET) {
        calendar_event_set event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_event_set(roster, head, &event);
    } else if (head->kind == SHIFTS_SLOT_EVENT_REMOVED) {
        calendar_drop_event event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_event_removed(roster, head, &event);
    }
}

static void shifts_fold_rows(shifts_roster *roster, const ev_head *head, const unsigned char *raw) {
    if (head->kind == STAFF_SHIFTS_ROW_SET) {
        staff_shift_row event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_row_set(roster, head, &event);
    } else if (head->kind == STAFF_SHIFTS_ROW_DROPPED) {
        staff_row_drop event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_row_dropped(roster, head, &event);
    } else if (head->kind == STAFF_SHIFTS_NOTE_SET) {
        staff_note event;
        uint32_t fixed = sizeof event;
        memcpy(&event, raw, fixed);
        shifts_roster_on_note_set(roster, head, &event, (ev_bytes){raw + fixed, head->len - fixed, 0});
    } else {
        shifts_fold_events(roster, head, raw);
    }
}

static void shifts_fold_meta(shifts_roster *roster, const ev_head *head, const unsigned char *raw) {
    if (head->kind == STAFF_SHIFTS_POSITION_SET) {
        staff_position event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_position_set(roster, head, &event);
    } else if (head->kind == STAFF_SHIFTS_DEFAULTS_SET) {
        staff_defaults event;
        uint32_t fixed = sizeof event;
        memcpy(&event, raw, fixed);
        shifts_roster_on_defaults_set(roster, head, &event, (ev_bytes){raw + fixed, head->len - fixed, 0});
    } else {
        shifts_fold_rows(roster, head, raw);
    }
}

void shifts_direct_fold_into(shifts_roster *roster, const ev_head *head, const void *payload) {
    const unsigned char *raw = payload;
    if (head->kind == EV_KIND_STARTED) {
        ev_started event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_started(roster, head, &event);
    } else if (head->kind == STAFF_CLOCK_TICK) {
        clock_tick event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_clock_tick(roster, head, &event);
    } else if (head->kind == STAFF_CLOCK_WAKE) {
        clock_wake event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_clock_wake(roster, head, &event);
    } else {
        shifts_fold_meta(roster, head, raw);
    }
}
