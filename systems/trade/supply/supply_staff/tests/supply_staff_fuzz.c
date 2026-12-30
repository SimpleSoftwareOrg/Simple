#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/trade/supply/supply_staff/tests/supply_staff_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 6, NIGHT = 20000, EVENTS = 6, MODEL_PLACES = 4, TIMES = 4 };

static int64_t model_pay[EVENTS][MODEL_PLACES][MODEL_PLACES];
static bool model_active[EVENTS][MODEL_PLACES][MODEL_PLACES];
static int64_t model_row_time[EVENTS][MODEL_PLACES][MODEL_PLACES];
static int32_t model_night[EVENTS];
static bool model_removed[EVENTS];
static int64_t model_event_time[EVENTS];

typedef struct fuzz_row {
    staff_kit_shift shift;
    uint8_t flags;
    uint8_t dropped;
    uint8_t reserved[2];
    uint32_t person;
    int64_t time_us;
} fuzz_row;

static void model_reset(void) {
    for (uint32_t event = 0; event < EVENTS; event++) {
        model_night[event] = 0;
        model_removed[event] = false;
        model_event_time[event] = 0;
        for (uint32_t position = 0; position < MODEL_PLACES; position++) {
            for (uint32_t slot = 0; slot < MODEL_PLACES; slot++) {
                model_pay[event][position][slot] = 0;
                model_active[event][position][slot] = false;
                model_row_time[event][position][slot] = INT64_MIN;
            }
        }
    }
}

static void place(uint8_t event, int32_t night, bool frozen, int64_t time_us) {
    if (frozen) staff_kit_frozen(event, night);
    else staff_kit_event(event, night);
    if (time_us < model_event_time[event]) return;
    model_event_time[event] = time_us;
    model_night[event] = night;
    model_removed[event] = false;
}

static void remove_event(uint8_t event, int64_t time_us) {
    staff_kit_removed(event);
    if (time_us < model_event_time[event]) return;
    model_event_time[event] = time_us;
    model_removed[event] = true;
}

static bool row_inactive(const fuzz_row *row) {
    return row->dropped != 0 || (row->flags & STAFF_ROW_REMOVED) != 0 || row->person == 0;
}

static void put_row(const fuzz_row *row) {
    const staff_kit_shift *shift = &row->shift;
    bool gone = row_inactive(row);
    if (row->dropped != 0) staff_kit_shift_dropped(shift->event, shift->position, shift->slot);
    else staff_kit_shift_put(shift, row->flags, row->person);
    if (shift->position == 0 || shift->slot == 0 || row->time_us < model_row_time[shift->event][shift->position][shift->slot]) return;
    model_row_time[shift->event][shift->position][shift->slot] = row->time_us;
    model_active[shift->event][shift->position][shift->slot] = !gone;
    model_pay[shift->event][shift->position][shift->slot] = gone ? 0 : shift->pay_cents;
}

static int32_t pay_of(uint8_t byte) {
    if (byte == 0) return STAFF_PAY_NONE;
    return byte == 1 ? 0 : byte * 100;
}

static void step(const uint8_t *bytes) {
    uint8_t event = (bytes[1] % EVENTS) & UINT8_MAX;
    uint32_t removed_person = (bytes[0] / 7u) % 2u == 0u ? 0u : 3u;
    staff_kit_shift shift = {.event = event, .position = (bytes[2] % MODEL_PLACES) & UINT8_MAX,
                             .slot = (bytes[3] % MODEL_PLACES) & UINT8_MAX, .pay_cents = pay_of(bytes[4])};
    int64_t time_us = bytes[5] % TIMES;
    staff_kit_time(time_us);
    switch (bytes[0] % 7u) {
    case 0: place(event, NIGHT + bytes[4] % 3, false, time_us); break;
    case 1: place(event, NIGHT + bytes[4] % 3, true, time_us); break;
    case 2: remove_event(event, time_us); break;
    case 3: put_row(&(fuzz_row){.shift = shift, .person = 3, .time_us = time_us}); break;
    case 4: put_row(&(fuzz_row){.shift = shift, .person = 0, .time_us = time_us}); break;
    case 5: put_row(&(fuzz_row){.shift = shift, .flags = STAFF_ROW_REMOVED, .person = removed_person, .time_us = time_us}); break;
    default: put_row(&(fuzz_row){.shift = shift, .dropped = 1, .time_us = time_us}); break;
    }
}

static void model_event_on(uint32_t event, int64_t *cents, uint32_t *shifts, uint32_t *no_pay) {
    for (uint32_t position = 0; position < MODEL_PLACES; position++) {
        for (uint32_t slot = 0; slot < MODEL_PLACES; slot++) {
            int64_t pay = model_pay[event][position][slot];
            if (!model_active[event][position][slot]) continue;
            (*shifts)++;
            if (pay < 0) (*no_pay)++;
            else *cents += pay;
        }
    }
}

static void model_on(int32_t night, int64_t *cents, uint32_t *shifts, uint32_t *no_pay) {
    *cents = 0;
    *shifts = 0;
    *no_pay = 0;
    for (uint32_t event = 0; event < EVENTS; event++) {
        if (model_night[event] != night || model_removed[event]) continue;
        model_event_on(event, cents, shifts, no_pay);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    staff_kit_reset();
    model_reset();
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) step(data + place);
    for (int32_t night = NIGHT; night < NIGHT + 3; night++) {
        supply_staff_pay got = supply_staff_pay_on(staff_kit_book(), night);
        int64_t want_cents = 0;
        uint32_t want_shifts = 0;
        uint32_t want_no_pay = 0;
        model_on(night, &want_cents, &want_shifts, &want_no_pay);
        if (got.cents != want_cents || got.shifts != want_shifts || got.no_pay != want_no_pay) abort();
    }
    if (staff_kit_book()->row_count > SUPPLY_STAFF_ROWS || staff_kit_book()->event_count > SUPPLY_STAFF_EVENTS) abort();
    return 0;
}
