#include "systems/trade/supply/supply_staff/tests/supply_staff_kit.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { EVENING_S = 79200 };

static supply_staff_state state;
static int64_t now;

supply_staff_book *staff_kit_book(void) {
    return &state.book;
}

void staff_kit_reset(void) {
    memset(&state, 0, sizeof state);
    now = 1;
}

void staff_kit_time(int64_t time_us) {
    now = time_us;
}

void staff_kit_fold(uint16_t kind, const void *bytes, uint32_t length) {
    const ev_selector *selector = &supply_staff_module.selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = now};
    now++;
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == kind && length >= fold->least) fold->fold(&state, &head, bytes);
    }
}

static void put_identity(uint8_t identity[SUPPLY_STAFF_ID_BYTES], uint8_t event) {
    memset(identity, 0, SUPPLY_STAFF_ID_BYTES);
    identity[0] = 'e';
    identity[1] = event;
}

int64_t staff_kit_night_start(int32_t night) {
    return eutime_local_to_utc(night, EVENING_S, SUPPLY_STAFF_UTC_OFFSET_S);
}

void staff_kit_event(uint8_t event, int32_t night) {
    calendar_event_set fact;
    memset(&fact, 0, sizeof fact);
    put_identity(fact.event_id, event);
    fact.start_utc = staff_kit_night_start(night);
    fact.end_utc = fact.start_utc + 21600;
    staff_kit_fold(TRADE_FOREIGN_CALENDAR_EVENT_SET, &fact, sizeof fact);
}

void staff_kit_frozen(uint8_t event, int32_t night) {
    staff_frozen fact;
    memset(&fact, 0, sizeof fact);
    put_identity(fact.event, event);
    fact.start_utc = staff_kit_night_start(night);
    fact.end_utc = fact.start_utc + 21600;
    staff_kit_fold(TRADE_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, &fact, sizeof fact);
}

void staff_kit_removed(uint8_t event) {
    calendar_drop_event fact;
    put_identity(fact.event_id, event);
    staff_kit_fold(TRADE_FOREIGN_CALENDAR_EVENT_REMOVED, &fact, sizeof fact);
}

void staff_kit_shift_put(const staff_kit_shift *shift, uint8_t flags, uint32_t person) {
    staff_shift_row fact;
    memset(&fact, 0, sizeof fact);
    put_identity(fact.event, shift->event);
    fact.position = shift->position;
    fact.slot = shift->slot;
    fact.flags = flags;
    fact.person = person;
    fact.pay_cents = shift->pay_cents;
    staff_kit_fold(TRADE_FOREIGN_STAFF_SHIFTS_ROW_SET, &fact, sizeof fact);
}

void staff_kit_shift_set(const staff_kit_shift *shift) {
    staff_kit_shift_put(shift, 0, 3);
}

void staff_kit_shift_dropped(uint8_t event, uint8_t position, uint8_t slot) {
    staff_row_drop fact;
    memset(&fact, 0, sizeof fact);
    put_identity(fact.event, event);
    fact.position = position;
    fact.slot = slot;
    staff_kit_fold(TRADE_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, &fact, sizeof fact);
}
